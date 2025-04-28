#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>

#define SERVER_FIFO "/tmp/server_fifo"
#define MAX_MSG 512

typedef struct {
    int id;
    char title[201];
    char authors[201];
    char year[5];
    char path[65];
} Document;

Document *documents = NULL;
int doc_count = 0;
char document_folder[256];

// Funções para load/save da base de dados

void index_new(char *msg);
void consulta(char *msg);
void delete(char *msg);
void handle_lines(char *msg);
void handle_search(char *msg);
void handle_shutdown();



int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Formato: %s (pasta) (cache_size)\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    strcpy(document_folder, argv[1]);
    int cache_size = atoi(argv[2]);
    
    unlink(SERVER_FIFO); // Apaga se já existir

    if (mkfifo(SERVER_FIFO, 0666) == -1) {
        perror("mkfifo");
        exit(EXIT_FAILURE);
    }


    // TODO: load() meta-informação persistente do disco

    char buffer[MAX_MSG];
    int server_fd;

    while (1) {
        
        server_fd = open(SERVER_FIFO, O_RDONLY);
        if (server_fd == -1) {
            perror("open server_fifo");
            exit(EXIT_FAILURE);
        }

        ssize_t bytes_read = read(server_fd, buffer, sizeof(buffer));
        if (bytes_read > 0) {
            buffer[bytes_read] = '\0'; // Termina string
            char operation = buffer[0];

            pid_t pid = fork();

            if (pid == 0){
                if (operation == 'a') index_new(buffer + 1);
                else if (operation == 'c') consulta(buffer + 1);
                else if (operation == 'd') delete(buffer + 1);
                else if (operation == 'l') handle_lines(buffer + 1);
                else if (operation == 's') handle_search(buffer + 1);
                else if (operation == 'f') handle_shutdown();

                close(server_fd);
                exit(0);
            } 
            
            else if (pid > 0){
                close(server_fd);
            } 
            
            else {
                perror("fork");
                close(server_fd);
            }
        } 
        
        else {
            close(server_fd);
        }
    }

    return 0;
}