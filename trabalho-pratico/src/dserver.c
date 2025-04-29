#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>
#include "../include/documents.h"

#define SERVER_FIFO "/tmp/server_fifo"
#define MAX_MSG 512



// Funções para load/save da base de dados


void handle_shutdown();



int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Formato: %s (pasta) (cache_size)\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    char document_folder[128];
    strcpy(document_folder, argv[1]);
    int cache_size = atoi(argv[2]);

    DocumentIndex *index = initDocumentIndex(document_folder,cache_size);
    
    unlink(SERVER_FIFO); // Apaga se já existir

    if (mkfifo(SERVER_FIFO, 0666) == -1) {
        perror("mkfifo");
        exit(EXIT_FAILURE);
    }

    loadIndexFromDisc(index);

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
                switch(operation){
                    case 'a':
                        if(adicionaDoc(buffer + 2,index)){
                            write(1,"Documento adicionado com sucesso",32);
                        } else {
                            write(2, "Erro ao adicionar ficheiro", 26);
                        }
                        break;

                    case 'c':
                        int id = atoi(buffer + 2);
                        Document *doc;
                        if (consultDocument(index, id, &doc)) {
                            printf("ID: %d\n", getDocumentID(doc));
                            printf("Título: %s\n", getDocumentTitle(doc));
                            printf("Autores: %s\n", getDocumentAuthors(doc));
                            printf("Ano: %d\n", getDocumentYear(doc));
                            printf("Ficheiro: %s\n", getDocumentPath(doc));
                            freeDocument(doc); // Não te esqueças disto!
                        } else {
                            fprintf(stderr, "Documento com ID %d não encontrado.\n", id);
                        }
                        break;

                    case 'd':
                        int id = atoi(buffer + 2);
                        if (removeDocument(index, id)) {
                            printf("Documento com ID %d removido com sucesso.\n", id);
                        } else {
                            fprintf(stderr, "Erro: documento com ID %d não encontrado.\n", id);
                        }
                        break;

                    //case 'l': // linhas

                    //case 's': // pesquisa

                    //case 'f': // shutdown

                    default:
                        fprintf(stderr,"Operacao invalida : %c",operation);
                }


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