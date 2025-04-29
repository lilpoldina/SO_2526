#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

#define SERVER_PIPE "/tmp/dserver_pipe"
#define MAX_BUFFER 512

// Definir a estrutura do pedido
typedef struct {
    char operation; // 'a', 'c', 'd', 'l', 's', 'f'
    char title[200];
    char authors[200];
    char year[5];
    char path[64];
    char response_pipe[64];
} Pedido;

// Função auxiliar para mostrar erro e sair
void erro(const char *msg) {
    perror(msg);
    exit(1);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Uso: %s inserir opções\n", argv[0]);
        exit(1);
    }

    Pedido pedido;
    memset(&pedido, 0, sizeof(pedido)); // tudo a zero

    // Interpretar a operação
    if (strcmp(argv[1], "-a") == 0) {
        if (argc != 6) {
            fprintf(stderr, "Uso correto: %s -a \"title\" \"authors\" \"year\" \"path\"\n", argv[0]);
            exit(1);
        }
        pedido.operation = 'a';
        strncpy(pedido.title, argv[2], sizeof(pedido.title) - 1);
        strncpy(pedido.authors, argv[3], sizeof(pedido.authors) - 1);
        strncpy(pedido.year, argv[4], sizeof(pedido.year) - 1);
        strncpy(pedido.path, argv[5], sizeof(pedido.path) - 1);
    }
    else if (strcmp(argv[1], "-c") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Uso correto: %s -c \"key\"\n", argv[0]);
            exit(1);
        }
        pedido.operation = 'c';
        strncpy(pedido.title, argv[2], sizeof(pedido.title) - 1);
    }
    else if (strcmp(argv[1], "-d") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Uso correto: %s -d \"key\"\n", argv[0]);
            exit(1);
        }
        pedido.operation = 'd';
        strncpy(pedido.title, argv[2], sizeof(pedido.title) - 1);
    }
    else if (strcmp(argv[1], "-l") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Uso correto: %s -l \"key\" \"keyword\"\n", argv[0]);
            exit(1);
        }
        pedido.operation = 'l';
        strncpy(pedido.title, argv[2], sizeof(pedido.title) - 1);   // key
        strncpy(pedido.authors, argv[3], sizeof(pedido.authors) - 1); // keyword
    }
    else if (strcmp(argv[1], "-s") == 0) {
        if (argc != 3 && argc != 4) {
            fprintf(stderr, "Uso correto: %s -s \"keyword\" [nº de processos]\n", argv[0]);
            exit(1);
        }
        pedido.operation = 's';
        strncpy(pedido.title, argv[2], sizeof(pedido.title) - 1); // keyword
        if (argc == 4) {
            strncpy(pedido.authors, argv[3], sizeof(pedido.authors) - 1); // número de processos 
        }
    }
    else if (strcmp(argv[1], "-f") == 0) {
        if (argc != 2) {
            fprintf(stderr, "Uso correto: %s -f\n", argv[0]);
            exit(1);
        }
        pedido.operation = 'f';
    }
    else {
        fprintf(stderr, "Operação inválida.\n");
        exit(1);
    }

    // Criar FIFO 
    pid_t pid = getpid();
    snprintf(pedido.response_pipe, sizeof(pedido.response_pipe), "/tmp/cli_%d", pid);

    if (mkfifo(pedido.response_pipe, 0666) == -1) {
        erro("Erro a criar FIFO de resposta");
    }

    // Enviar o pedido ao servidor
    int fd_server = open(SERVER_PIPE, O_WRONLY);
    if (fd_server == -1) {
        unlink(pedido.response_pipe);
        erro("Erro ao abrir o pipe do servidor");
    }

    if (write(fd_server, &pedido, sizeof(pedido)) == -1) {
        close(fd_server);
        unlink(pedido.response_pipe);
        erro("Erro ao escrever no pipe do servidor");
    }
    close(fd_server);

    // Ler a resposta do servidor
    int fd_resp = open(pedido.response_pipe, O_RDONLY);
    if (fd_resp == -1) {
        unlink(pedido.response_pipe);
        erro("Erro ao abrir o FIFO de resposta");
    }

    char buffer[MAX_BUFFER];
    int n = read(fd_resp, buffer, sizeof(buffer) - 1);
    if (n > 0) {
        buffer[n] = '\0';
        printf("%s\n", buffer);
    }

    close(fd_resp);
    unlink(pedido.response_pipe);

    return 0;
}
