#include <stdio.h>
#include <stdlib.h>
#include "../include/documents.h"



int main() {
    // Cria o índice de documentos
    DocumentIndex *index = initDocumentIndex("./index", 10);
    if (!index) {
        printf("Erro a inicializar índice.\n");
        return 1;
    }

    // Cria um novo documento
    Document *doc = createDocument("Titulo ex teste", "Autor ex", 2024, "/home/rodrigo/Transferências/DatasetTest/Gdataset/Gdataset/5.txt");
    if (!doc) {
        printf("Erro a criar documento.\n");
        freeDocumentIndex(index);
        return 1;
    }

    // Adiciona o documento
    int new_id;
    if (addDocument(index, getDocumentTitle(doc), getDocumentAuthors(doc), getDocumentYear(doc), getDocumentPath(doc), &new_id)) {
        printf("Documento adicionado com id = %d\n", new_id);
    } else {
        printf("Falha ao adicionar documento.\n");
    }

    // Liberta o documento temporário criado
    freeDocument(doc);

    // Consulta o documento adicionado
    Document *doc_out;
    if (consultDocument(index, new_id, &doc_out)) {
        printf("Documento consultado: %s de %s\n", getDocumentTitle(doc_out), getDocumentAuthors(doc_out));
        freeDocument(doc_out);
    } else {
        printf("Documento não encontrado.\n");
    }

    // Grava o índice em disco
    saveIndexToDisc(index);

    // Pesquisa palavra-chave
    int linhas;
    if (countLineswKey(index, new_id, "and", &linhas)) {
        printf("Número de linhas com a keyword: %d\n", linhas);
    } else {
        printf("Falha na contagem de linhas.\n");
    }

    // Pesquisa concorrente
    int matching_ids[MAX_DOCS];
    int matching_count = 0;
    if (pesquisaConcorrente(index, "Edition", 2, matching_ids, &matching_count)) {
        printf("Documentos com a keyword:\n");
        for (int i = 0; i < matching_count; i++) {
            printf("ID: %d\n", matching_ids[i]);
        }
    } else {
        printf("Falha na pesquisa concorrente.\n");
    }

    // Remove documento
    if (removeDocument(index, new_id)) {
        printf("Documento removido.\n");
    } else {
        printf("Falha ao remover documento.\n");
    }

    // Liberta tudo
    freeDocumentIndex(index);

    return 0;
}
