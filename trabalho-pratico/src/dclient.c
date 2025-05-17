#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "../include/documents.h"

#define SERVER_FIFO "../tmp/server_fifo"
#define MAX_BUFFER 512


typedef enum {
    CMD_ADD,
    CMD_CONSULT,
    CMD_REMOVE,
    CMD_COUNT_LINES,
    CMD_SEARCH,
    CMD_SEARCH_PARALLEL,
    CMD_SHUTDOWN,
    CMD_LIST

} CommandType;

typedef struct {
    CommandType cmd;
    char fifo_resp[64];  // FIFO do cliente
    char title[200];
    char authors[200];
    char year[8];
    char path[64];
    char key[16];
    char keyword[64];
    int n_proc;
} Request;


void writeStr(const char *str) {
    write(STDOUT_FILENO, str, strlen(str)); // escreve no stdout (fd=1)
}

void usage() {
    writeStr("Uso:\n");
    writeStr("  ./dclient -a \"title\" \"authors\" \"year\" \"path\"\n");
    writeStr("  ./dclient -c \"key\"\n");
    writeStr("  ./dclient -d \"key\"\n");
    writeStr("  ./dclient -l \"key\" \"keyword\"\n");
    writeStr("  ./dclient -s \"keyword\" [nr_processes]\n");
    writeStr("  ./dclient -t\n");
    writeStr("  ./dclient -f\n");
    _exit(1);
}



int main(int argc, char *argv[]) {

    Request req;
    char message[MAX_BUFFER];
    char buffer[MAX_BUFFER];
    memset(&req, 0, sizeof(Request));

    pid_t pid = getpid();

    //Criar um FIFO unico a cada client
    char clientFifo[64];
    snprintf(clientFifo, sizeof(clientFifo), "../tmp/clientFifo_%d", pid);
    strncpy(req.fifo_resp, clientFifo, sizeof(req.fifo_resp));
    mkfifo(clientFifo, 0666);

    //Parse dos argumentos
    if(argc < 2) usage();

    //Para comando ADD
    if(strcmp(argv[1], "-a") == 0 && argc == 6) {
        req.cmd = CMD_ADD;


        strncpy(req.title, argv[2], sizeof(req.title));
        strncpy(req.authors, argv[3], sizeof(req.authors));
        strncpy(req.year, argv[4], sizeof(req.year));
        strncpy(req.path, argv[5], sizeof(req.path));
        snprintf(message, sizeof(message), "ADD|%d|%s|%s|%s|%s", pid, req.title, req.authors, req.year, req.path);
    }

    //Comando CONSULT
    else if(strcmp(argv[1], "-c") == 0 && argc == 3) {
        req.cmd = CMD_CONSULT;

        strncpy(req.key, argv[2], sizeof(req.key));
        snprintf(message, sizeof(message), "CONSULT|%d|%s", pid, req.key);
    }

    //Comando REMOVE
    else if(strcmp(argv[1], "-d") == 0 && argc == 3) {
        req.cmd = CMD_REMOVE;

        strncpy(req.key, argv[2], sizeof(req.key));
        snprintf(message, sizeof(message), "REMOVE|%d|%s", pid, req.key);
    }

    //Comando COUNT LINES
    else if (strcmp(argv[1], "-l") == 0 && argc == 4) {
        req.cmd = CMD_COUNT_LINES;

        strncpy(req.key, argv[2], sizeof(req.key));
        strncpy(req.keyword, argv[3], sizeof(req.keyword));
        snprintf(message, sizeof(message), "COUNTLINES|%d|%s|%s", pid, req.key, req.keyword);
    }

    //Comando LIST
    else if(strcmp(argv[1], "-t") == 0 && argc == 2) {
        req.cmd = CMD_LIST;

        snprintf(message, sizeof(message), "LIST|%d", pid);
    }

    //Pesquisa concorrente / pesquisa normal
    else if(strcmp(argv[1], "-s") == 0 && (argc == 3 || argc == 4)) {
        strncpy(req.keyword, argv[2], sizeof(req.keyword));

        if(argc == 4) {
            req.cmd = CMD_SEARCH_PARALLEL;
            req.n_proc = atoi(argv[3]);
            snprintf(message, sizeof(message), "SEARCHPAR|%d|%s|%d", pid, req.keyword, req.n_proc);
        }

        else {
            req.cmd = CMD_SEARCH;
            snprintf(message, sizeof(message), "SEARCH|%d|%s", pid, req.keyword);
        }
    }

    //Comando SHUTDOWN
    else if(strcmp(argv[1], "-f") == 0 && argc == 2) {
        req.cmd = CMD_SHUTDOWN;
        snprintf(message, sizeof(message), "SHUTDOWN|%d", pid);
    }

    else usage();


    //Enviar pedido ao servidor
    int fd_server = open(SERVER_FIFO, O_WRONLY);
    if(fd_server < 0) {
        writeStr("Erro ao abrir o fifo do server\n");
        unlink(clientFifo);
        _exit(1);
    }

    write(fd_server, message, strlen(message));
    close(fd_server);

    //Ler a resposta do servidor
    int fd_resp = open(clientFifo, O_RDONLY);
    if(fd_resp < 0) {
        writeStr("Erro ao abrir o fifo do client\n");
        unlink(clientFifo);
        _exit(1);
    }

    ssize_t n = read(fd_resp, buffer, sizeof(buffer) - 1);
    if(n > 0) {
        buffer[n] = '\0';
        write(STDOUT_FILENO, buffer, n);
    }
    else writeStr("Sem resposta do server\n");

    close(fd_resp);
    unlink(clientFifo);

    return 0;
}