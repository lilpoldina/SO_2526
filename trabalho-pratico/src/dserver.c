#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>
#include "../include/documents.h"

#define SERVER_FIFO "../tmp/server_fifo"
#define MAX_MSG 512

typedef struct {
    DocumentIndex *index;
    int fd_write;
    volatile sig_atomic_t running;
} ServerContext;

void cleanupAndExit(ServerContext *ctx) {
    unlink(SERVER_FIFO);
    freeDocumentIndex(ctx->index);
    if (ctx->fd_write >= 0) close(ctx->fd_write);
    exit(0);
}


int openClientFIFO(int pid) {
    char fifo_path[64];
    snprintf(fifo_path, sizeof(fifo_path), "../tmp/clientFifo_%d", pid);
    return open(fifo_path, O_WRONLY);
}



void sendResponse(int fd_out, const char *response) {
    write(fd_out, response, strlen(response));
    close(fd_out);
}



// ======================== Parent Commands ========================
void handleParentCommand(const char *cmd, int pid, char *args, ServerContext *ctx) {
    int fd_out = openClientFIFO(pid);
    if (fd_out < 0) return;

    char response[1024] = {0};

    if (strcmp(cmd, "SHUTDOWN") == 0) {
        snprintf(response, sizeof(response), "Server is shutting down\n");
        sendResponse(fd_out, response);
        cleanupAndExit(ctx);
    }

    if (strcmp(cmd, "ADD") == 0) {
        char *title = strsep(&args, "|");
        char *authors = strsep(&args, "|");
        char *year = strsep(&args, "|");
        char *path = strsep(&args, "|");

        if (!title || !authors || !year || !path) {
            snprintf(response, sizeof(response), "Error: missing fields in ADD\n");
        } else {
            int new_id;
            if (addDocument(ctx->index, title, authors, atoi(year), path, &new_id)) {
                snprintf(response, sizeof(response), "Document %d indexado\n", new_id);
            } else {
                snprintf(response, sizeof(response), "Erro ao adicionar o documento\n");
            }
        }
    }

    else if (strcmp(cmd, "REMOVE") == 0) {
        int id = atoi(strsep(&args, "|"));
        if (removeDocument(ctx->index, id)) {
            snprintf(response, sizeof(response), "Index entry %d deleted\n", id);
        } else {
            snprintf(response, sizeof(response), "Failed to delete document %d\n", id);
        }
    }
    else if (strcmp(cmd, "LIST") == 0) {
        Document *docs[MAX_DOCS];  // tamanho fixo de buffer
        int count = 0;

        if (listAllDocuments(ctx->index, docs, MAX_DOCS, &count)) {
            char temp[1024] = {0};

            for (int i = 0; i < count; i++) {
               Document *d = docs[i];
               char line[256];
               snprintf(line, sizeof(line), 
                         "ID: %d | Title: %s | Authors: %s | Year: %d\n",
                         getDocumentID(d), getDocumentTitle(d),
                         getDocumentAuthors(d), getDocumentYear(d));
                strncat(temp, line, sizeof(temp) - strlen(temp) - 1);
            }

            snprintf(response, sizeof(response), "%s", temp);
        } else {
            snprintf(response, sizeof(response), "No documents indexed.\n");
        }
    }

    else {
        snprintf(response, sizeof(response), "Unknown command: %s\n", cmd);
    }

    sendResponse(fd_out, response);
}

// ======================== Child Commands ========================
void handleChildCommand(const char *cmd, int pid, char *args, ServerContext *ctx) {
    int fd_out = openClientFIFO(pid);
    if (fd_out < 0) return;

    char response[1024] = {0};

    if (strcmp(cmd, "CONSULT") == 0) {
        int id = atoi(strsep(&args, "|"));
        Document *doc = NULL;

        if (consultDocument(ctx->index, id, &doc) && doc) {
            snprintf(response, sizeof(response),
                     "Title: %s\nAuthors: %s\nYear: %d\nPath: %s\n",
                     getDocumentTitle(doc), getDocumentAuthors(doc),
                     getDocumentYear(doc), getDocumentPath(doc));
            freeDocument(doc);
        } else {
            snprintf(response, sizeof(response), "Document with ID %d not found\n", id);
        }
    }

    else if (strcmp(cmd, "COUNTLINES") == 0) {
        int id = atoi(strsep(&args, "|"));
        char *key = strsep(&args, "|");
        int lines;

        if (countLineswKey(ctx->index, id, key, &lines)) {
            snprintf(response, sizeof(response), "%d\n", lines);
        } else {
            snprintf(response, sizeof(response), "Error counting lines in document %d\n", id);
        }
    }

    else if (strcmp(cmd, "SEARCH") == 0 || strcmp(cmd, "SEARCHPAR") == 0) {
        char *keyword = strsep(&args, "|");
        int nProc = atoi(strsep(&args, "|") ?: "1");

        int ids[MAX_DOCS], count = 0;
        if (pesquisaConcorrente(ctx->index, keyword, nProc, ids, &count)) {
            char temp[1024] = "[";
            for (int i = 0; i < count; i++) {
                char idStr[12];
                snprintf(idStr, sizeof(idStr), "%d", ids[i]);
                strcat(temp, idStr);
                if (i != count - 1) strcat(temp, ",");
            }
            strcat(temp, "]\n");
            strncpy(response, temp, sizeof(response));
        } else {
            snprintf(response, sizeof(response), "Error during search\n");
        }
    }

    sendResponse(fd_out, response);
}

// ======================== Command Dispatcher ========================
void processCommand(const char *msg, ServerContext *ctx) {
    char buffer[MAX_MSG];
    strncpy(buffer, msg, MAX_MSG - 1);
    buffer[MAX_MSG - 1] = '\0';

    char *rest = buffer;
    char *cmd = strsep(&rest, "|");
    char *pid_str = strsep(&rest, "|");
    if (!cmd || !pid_str) return;

    int pid = atoi(pid_str);

    int is_child_cmd = (
        strcmp(cmd, "CONSULT") == 0 ||
        strcmp(cmd, "COUNTLINES") == 0 ||
        strcmp(cmd, "SEARCH") == 0 ||
        strcmp(cmd, "SEARCHPAR") == 0
    );

    // ==================== PAI trata da cache antes do fork ====================
    if (is_child_cmd) {
        if (strcmp(cmd, "CONSULT") == 0 || strcmp(cmd, "COUNTLINES") == 0) {
            // CONSULT e COUNTLINES recebem o id como primeiro argumento
            char *temp_rest = strdup(rest);  // copia para nao modificar original
            char *temp_ptr = temp_rest;
            char *id_str = strsep(&temp_ptr, "|");
            if (id_str) {
                int id = atoi(id_str);
                cacheDocument(ctx->index, id);  // garante que está na cache
            }
            free(temp_rest);
        }

        // só depois da verificação faz fork
        if (fork() == 0) {
            handleChildCommand(cmd, pid, rest, ctx);
            _exit(0);
        }
    } else {
        handleParentCommand(cmd, pid, rest, ctx);
    }
}


// ======================== Main ========================
int main(int argc, char *argv[]) {
    if (argc < 3) {
        const char *msg = "Usage: ./dserver <document_folder> <cache_size>\n";
        write(STDERR_FILENO, msg, strlen(msg));
        return 1;
    }

    ServerContext context;
    ServerContext *ctx = &context;
    ctx->index = loadOrInitDocumentIndex(argv[1], atoi(argv[2]));
    ctx->running = 1;

    unlink(SERVER_FIFO);
    mkfifo(SERVER_FIFO, 0666);

    int fd_read = open(SERVER_FIFO, O_RDONLY);
    if (fd_read < 0) {
        perror("open");
        return 1;
    }

    ctx->fd_write = open(SERVER_FIFO, O_WRONLY);
    if (ctx->fd_write < 0) {
        perror("open write");
        close(fd_read);
        return 1;
    }

    char msg[MAX_MSG];
    ssize_t bytes;
    while ((bytes = read(fd_read, msg, sizeof(msg) - 1)) > 0) {
        msg[bytes] = '\0';
        processCommand(msg, ctx);
    }

    close(fd_read);
    close(ctx->fd_write);
    return 0;
}
