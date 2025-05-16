#ifndef DOCUMENT_H
#define DOCUMENT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

#define MAX_DOCS 2200
#define MAX_CACHE 1024

typedef struct document Document;

typedef struct docCache DocCache;

typedef struct documentIndex DocumentIndex;

// Inicializa o índice (chamado no main do servidor)
DocumentIndex *loadOrInitDocumentIndex(const char *baseF, int cacheS);

const char *getDocumentTitle(Document *doc);

const char *getDocumentAuthors(Document *doc);

int getCount(DocumentIndex *ind);

int getDocumentYear(Document *doc);

const char *getDocumentPath(Document *doc);

int getDocumentCount(DocumentIndex *index);

int getDocumentIDByIndex(DocumentIndex *index, int pos);


int getDocumentID(Document *doc);

// Adiciona um novo documento. Retorna 1 se sucesso, 0 se erro. new_id recebe o ID atribuído.
int addDocument(DocumentIndex *index, const char *title, const char *authors, int year, const char *path, int *new_id);

// Consulta um documento pelo id. Retorna 1 se sucesso, 0 se não encontrado.
int consultDocument(DocumentIndex *index, int id, Document **doc_out);

// Remove um documento pelo id. Retorna 1 se sucesso, 0 se não encontrado.
int removeDocument(DocumentIndex *index, int id);

// Conta o número de linhas que contêm a keyword num documento. Retorna 1 se sucesso, 0 se erro.
int countLineswKey(DocumentIndex *index, int id, const char *keyword, int *lines_out);

// Pesquisa documentos que contêm uma keyword usando vários processos.
// Preenche matching_ids (array) e matching_count (quantos encontrou).
int pesquisaConcorrente(DocumentIndex *index, const char *keyword, int nr_processes, int *matching_ids, int *matching_count);


// Libertar o índice
void freeDocumentIndex(void *index);

int documentByID(DocumentIndex *index, int id);

void saveIndexToDisc(DocumentIndex *index);

void loadIndexFromDisc(DocumentIndex *index);

int adicionaDoc(const char *dados, DocumentIndex *index);

Document *obterDocumentoDaCache(DocumentIndex *index, int id);


// Cria um novo Document
Document *createDocument(const char *title, const char *authors, int year, const char *path);

// Liberta um Document
void freeDocument(void *doc);

Document *obterDocumentoDaCache(DocumentIndex *index, int id);

Document *cacheDocument(DocumentIndex *index, int id); 


// REST IN PISS REMOVEASPAS


#endif