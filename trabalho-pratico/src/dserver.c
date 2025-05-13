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


volatile sig_atomic_t running = 1;
DocumentIndex *global_index;
int fd_write_global;

void handle_shutdown(int sig) {
    running = 0;
    unlink(SERVER_FIFO);
    freeDocumentIndex(global_index);

    if(fd_write_global >= 0) {
        close(fd_write_global);
    }
}

void handleParentCommand(char *cmd, int pid, char *rest) {

    char client_fifo[64];
    snprintf(client_fifo, sizeof(client_fifo), "../tmp/clientFifo_%d", pid);
    int fd_out = open(client_fifo, O_WRONLY);
    if (fd_out < 0) return;

    char response[1024] = {0};

    //SHUTDOWN
    if(strcmp(cmd, "SHUTDOWN") == 0) {
        snprintf(response, sizeof(response), "Server is shutting down\n");
        write(fd_out, response, strlen(response));
        close(fd_out);
        kill(getpid(), SIGINT);
        return;
    }

    //ADD
    else if(strcmp(cmd, "ADD") == 0) {
        int new_id;
        char *title   = strsep(&rest, "|");
        char *authors = strsep(&rest, "|");
        char *year    = strsep(&rest, "|");
        char *path    = strsep(&rest, "|");

        if (!title || !authors || !year || !path) {
            snprintf(response, sizeof(response), "Error: missing fields in ADD\n");
        }
        else if(addDocument(global_index, title, authors, atoi(year), path, &new_id)) {
            snprintf(response, sizeof(response), "Document %d indexado\n", new_id);
        }
        else {
            snprintf(response, sizeof(response), "Erro a adicionar o document\n");
        }
    }

    //REMOVE
    else if(strcmp(cmd, "REMOVE") == 0) {
        char *idC = strsep(&rest, "|");
        int id = atoi(idC);

        if (removeDocument(global_index, id)) {
            snprintf(response, sizeof(response), "Index entry %d deleted\n", id);
        } else {
            snprintf(response, sizeof(response), "Failed to delete document %d\n", id);
        }
    }

    else {
        snprintf(response, sizeof(response), "Unknown command: %s\n", cmd);
    }

    write(fd_out, response, strlen(response));
    close(fd_out);
}

void handleChildCommand(char *cmd, int pid, char *rest) {
    char client_fifo[64];
    snprintf(client_fifo, sizeof(client_fifo), "../tmp/clientFifo_%d", pid);
    int fd_out = open(client_fifo, O_WRONLY);
    if (fd_out < 0) return;

    char response[1024] = {0};

    if(strcmp(cmd, "CONSULT") == 0) {
        char *idC = strsep(&rest, "|");
        int id = atoi(idC);

        Document *doc = NULL;
        if(consultDocument(global_index, id, &doc) && doc) {
            snprintf(response, sizeof(response), 
                "Title: %s\nAuthors: %s\nYear: %d\nPath: %s\n",
                getDocumentTitle(doc), getDocumentAuthors(doc), getDocumentYear(doc), getDocumentPath(doc));
            freeDocument(doc);
        } else {
            snprintf(response, sizeof(response), "Document with ID %d not found\n", id);
        }
    }

    else if(strcmp(cmd, "COUNTLINES") == 0) {
        char *idC = strsep(&rest, "|");
        char *key = strsep(&rest, "|");

        int id = atoi(idC);
        int lines;
        if (countLineswKey(global_index, id, key, &lines)) {
            snprintf(response, sizeof(response), "%d\n", lines);
        } else {
            snprintf(response, sizeof(response), "Error counting lines in document %d\n", id);
        }
    }

    else if(strcmp(cmd, "SEARCH") == 0 || strcmp(cmd, "SEARCHPAR") == 0) {
        char *keyword = strsep(&rest, "|");
        char *nProcC = strsep(&rest, "|");

        int nProc = (nProcC != NULL) ? atoi(nProcC) : 1;
        int ids[MAX_DOCS];
        int count = 0;

        if(pesquisaConcorrente(global_index, keyword, nProc, ids, &count)) {
            char temp[1024] = "[";
            for(int i = 0; i < count; i++) {
                char idC[12];
                snprintf(idC, sizeof(idC), "%d", ids[i]);
                strcat(temp, idC); 
                if(i != count - 1) strcat(temp, ",");
            }
            strcat(temp, "]\n");
            strncpy(response, temp, sizeof(response));
        } else {
            snprintf(response, sizeof(response), "Error during search\n");
        }
    }

    write(fd_out, response, strlen(response));
    close(fd_out);
}






void processCommand(const char *msg) {
    char command[MAX_MSG];
    strncpy(command, msg, MAX_MSG);
    command[MAX_MSG -1] = '\0';

    char *rest = command;
    char *token;

    token = strsep(&rest, "|"); // fica com o comando -a, -c etc
    if(!token) return;
    char *cmd = token;

    token = strsep(&rest, "|"); // pid do cliente
    if(!token) return;
    int pid = atoi(token);

    int is_child_command = (
        strcmp(cmd, "CONSULT") == 0 || 
        strcmp(cmd, "COUNTLINES") == 0 || 
        strcmp(cmd, "SEARCH") == 0 || 
        strcmp(cmd, "SEARCHPAR") == 0
    );

    if (is_child_command) {
        pid_t child = fork();

        if (child == 0) {
            handleChildCommand(cmd, pid, rest);  // NOVA FUNÇÃO
            _exit(0);
        }

        return; // pai retorna sem processar
    }

    // Comandos tratados pelo processo pai
    handleParentCommand(cmd, pid, rest); // NOVA FUNÇÃO
}



int main(int argc, char *argv[]) {

    if (argc < 3) {
        write(STDERR_FILENO, "Usage: ./dserver <document_folder> <cache_size>\n", 49);
        return 1;
    }

    signal(SIGINT, handle_shutdown);
    signal(SIGCHLD, SIG_IGN);  // evita processos zumbis

    global_index = loadOrInitDocumentIndex(argv[1], atoi(argv[2]));


    unlink(SERVER_FIFO);
    mkfifo(SERVER_FIFO, 0666);

    int fd_read = open(SERVER_FIFO, O_RDONLY );
    if (fd_read < 0) {
        perror("open");
        return 1;
    }

    int fd_write = open(SERVER_FIFO, O_WRONLY);
    if (fd_write < 0) {
        perror("open write");
        close(fd_read);
        return 1;
    }
    fd_write_global = fd_write;


    char msg[512];
    ssize_t bytes;

    while((bytes = read(fd_read, msg, sizeof(msg) - 1)) > 0) {
        msg[bytes] = '\0';
        processCommand(msg);
    }

    

    close(fd_read);
    close(fd_write);
    return 0;
}