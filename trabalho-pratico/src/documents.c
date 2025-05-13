#include "../include/documents.h"

struct document {
    int id;
    char title[200];
    char authors[200];
    int year;
    char path[128];
};

struct docCache {
    int id;
    Document doc;
};

struct documentIndex {
    Document docs[MAX_DOCS];
    int count;
    char baseFolder[256];
    int maxCache;
    DocCache cache[MAX_CACHE];
    int tamanhoCache;
};


Document *createDocument(const char *t, const char *a, int y, const char *p) {
    Document *doc = malloc(sizeof(Document));
    if (!doc) {
        perror("malloc");
        return NULL;
    }
    doc->id = 0; // Será atribuído no addDocument

    strncpy(doc->title, t, sizeof(doc->title));
    strncpy(doc->authors, a, sizeof(doc->authors));
    doc->year = y;
    strncpy(doc->path, p, sizeof(doc->path));

    return doc;
}

void freeDocument(void *doc) {
    Document *d = (Document*)doc;
    if (d) {
        free(d);
    }
}


const char *getDocumentTitle(Document *doc) {
    return doc->title;
}

int getCount(DocumentIndex *ind) {
    return ind->count;
}

const char *getDocumentAuthors(Document *doc) {
    return doc->authors;
}

int getDocumentYear(Document *doc) {
    return doc->year;
}

const char *getDocumentPath(Document *doc) {
    return doc->path;
}

int getDocumentID(Document *doc) {
    return doc->id;
}



//Auxiliar para encontrar um documento pelo ID
int documentByID(DocumentIndex *index, int idS) {
    for(int i = 0; i < index->count; i++) {
        if(index->docs[i].id == idS) {
            return i;
        }
    }
    return -1;
}

void saveIndexToDisc(DocumentIndex *index) {
    int fd = open("../index/index.dat", O_WRONLY | O_CREAT | O_TRUNC, 0644);

    if(fd < 0) {
        perror("open");
        return;
    }

    ssize_t written = write(fd, index, sizeof(DocumentIndex));

    if(written < 0 ) {
        perror("write");
    }
    else if(written != sizeof(DocumentIndex)) {
        write(2, "Write incompleto\n", 18);
    }

    close(fd);
}


void loadIndexFromDisc(DocumentIndex *index) {
    int fd = open("../index/index.dat", O_RDONLY);

    if(fd < 0) {
        perror("open");
        return;
    }

    ssize_t readBytes = read(fd, index, sizeof(DocumentIndex));
    
    if(readBytes < 0) {
        perror("read");
    }
    else if(readBytes != sizeof(DocumentIndex)) {
        write(2, "Read incompleto\n", 17);
    }

    close(fd);
}




DocumentIndex *loadOrInitDocumentIndex(const char *baseF, int cacheS) {
    DocumentIndex *index = malloc(sizeof(DocumentIndex));
    if (!index) {
        perror("malloc");
        return NULL;
    }

    int fd = open("../index/index.dat", O_RDONLY);
    if (fd >= 0) {
        close(fd);
        loadIndexFromDisc(index);
        strncpy(index->baseFolder, baseF, sizeof(index->baseFolder));
        index->maxCache = cacheS;
    } else {
        index->count = 0;
        strncpy(index->baseFolder, baseF, sizeof(index->baseFolder));
        index->maxCache = cacheS;
        saveIndexToDisc(index);
    }

    return index;
}

void freeDocumentIndex(void *index) {
    DocumentIndex *i = (DocumentIndex*)index;
    if(i) {
        free(i);
    }
}


int addDocument(DocumentIndex *index, const char *titleC, const char *authorsC, int yearC, const char *pathC, int *new_id) {
    if(index->count >= MAX_DOCS) return 0;

    Document *doc = createDocument(titleC, authorsC, yearC, pathC);
    if(!doc) return 0;

    int max_id = 0;
    for (int i = 0; i < index->count; i++) {
    if (index->docs[i].id > max_id)
        max_id = index->docs[i].id;
    }
    doc->id = max_id + 1;

    index->docs[index->count++] = *doc;
    *new_id = doc->id;

    saveIndexToDisc(index);
    free(doc);
    return 1;
}

Document *obterDocumentoDaCache(DocumentIndex *index, int id) {
    //verifica se já está na cache
    for (int i = 0; i < index->tamanhoCache; i++) {
        if (index->cache[i].id == id) {
            return &index->cache[i].doc;
        }
    }

    //não estando na cache, procura no array principal
    int pos = documentByID(index, id);
    if (pos == -1) return NULL;

    //adiciona à cache usando FIFO
    if (index->tamanhoCache < index->maxCache) {
        index->cache[index->tamanhoCache].id = id;
        index->cache[index->tamanhoCache].doc = index->docs[pos];
        index->tamanhoCache++;
        return &index->cache[index->tamanhoCache - 1].doc;
    } 
    else {
        // cache cheia remove o mais antigo
        for (int i = 1; i < index->maxCache; i++) {
            index->cache[i - 1] = index->cache[i];
        }
        // adiciona na ultima posição
        index->cache[index->maxCache - 1].id = id;
        index->cache[index->maxCache - 1].doc = index->docs[pos];
        return &index->cache[index->maxCache - 1].doc;
    }
}



int consultDocument(DocumentIndex *index, int idC, Document **doc_out) {
    Document *cached = obterDocumentoDaCache(index, idC);
    if (!cached) return 0;

    *doc_out = malloc(sizeof(Document));
    if (!*doc_out) return 0;

    **doc_out = *cached;
    return 1;
}


int removeDocument(DocumentIndex *index, int idC) {
    int pos = documentByID(index, idC);
    if (pos == -1) return 0;

    //remove do array principal
    index->docs[pos] = index->docs[index->count - 1];
    index->count--;

    //remove da cache, se lá estiver
    for (int i = 0; i < index->tamanhoCache; i++) {
        if (index->cache[i].id == idC) {
            //shift dos elementos seguintes
            for (int j = i; j < index->tamanhoCache - 1; j++) {
                index->cache[j] = index->cache[j + 1];
            }
            index->tamanhoCache--;
            break; 
        }
    }

    saveIndexToDisc(index);

    return 1;
}



int countLineswKey(DocumentIndex *index, int idC, const char *keyword, int *lines) {
    
    Document *doc = obterDocumentoDaCache(index, idC);
    if (!doc) return 0;

    int pipefd[2];
    if(pipe(pipefd) == -1) {
        write(2, "Erro a criar o pipe\n", 20);
        return 0;
    }

    pid_t pid = fork();
    if(pid < 0) {
        write(2, "Erro no fork\n", 13);
        return 0;
    }

    char path[512];
    if(index->baseFolder[strlen(index->baseFolder) - 1] == '/'){
        snprintf(path, sizeof(path), "%s%s", index->baseFolder, doc->path);
    }
    else{
        snprintf(path, sizeof(path), "%s/%s", index->baseFolder, doc->path);
    }
    

    //Processo filho
    if(pid == 0) {
        close(pipefd[0]); // fecha read end
        dup2(pipefd[1], STDOUT_FILENO); //stdout passa a ser o pipe(write end)
        close(pipefd[1]);

        //Substitui o processo filho pelo grep (lê linhas de um ficheiro, procura linhas que contem a keyword e conta essas linhas)
        execlp("grep", "grep", "-c", keyword, path, (char *)NULL);

        //Se o exec falhar
        write(2, "Erro no exec\n", 13);
        _exit(1);
    }

    else {
        close(pipefd[1]); // fecha write end

        char buffer[128];
        ssize_t n = read(pipefd[0], buffer, sizeof(buffer) - 1);

        if(n <= 0)  { //nao havia nada pra ler
            close(pipefd[0]);
            waitpid(pid, NULL, 0);
            return 0;
        }

        buffer[n] = '\0';

        close(pipefd[0]);
        waitpid(pid, NULL, 0);

        *lines = atoi(buffer);
        return 1;
    }
}

int pesquisaConcorrente(DocumentIndex *index, const char *keyword, int nProcessos, int *matching_ids, int *matching_count) {

    int totalDocs = index->count;
    int active = 0;
    int pipefd[2];
    pid_t pids[totalDocs];
    *matching_count = 0;    

    //Fazer o pipe que vai ser reutilizado para todos os docs
    if(pipe(pipefd) == -1) {
        write(2, "Erro no pipe\n", 13);
        return 0;
    }

    //Fazer todos os pids
    for(int i = 0; i < totalDocs; i++) {
        pid_t pid = fork();
        char path[512];
        if(index->baseFolder[strlen(index->baseFolder)-1] == '/'){
            snprintf(path, sizeof(path), "%s%s", index->baseFolder, index->docs[i].path);
        }
        else{
            snprintf(path, sizeof(path), "%s/%s", index->baseFolder, index->docs[i].path);
        }

        if(pid == -1) {
            write(2, "Erro no fork\n", 13); //se for preciso altera se para dizer em que doc ocorreu o erro
            continue;
        }

        if(pid == 0) { // Processo filho

            //So escreve no pipe se encontra a keyword
            close(pipefd[0]); // fecha read end

            Document *doc = obterDocumentoDaCache(index, index->docs[i].id);
            if(!doc) _exit(1);

            char path[512];
            if(index->baseFolder[strlen(index->baseFolder)-1]=='/'){
                snprintf(path,sizeof(path),"%s%s",index->baseFolder,doc->path);
            }
            else {
                snprintf(path,sizeof(path),"%s%s", index->baseFolder, doc->path);
            }

            //Executa grep -q (quiet não imprime nada)
            execlp("grep", "grep", "-q", keyword, path, (char *)NULL);

            //se exec falhar
            write(2, "Erro no exec\n", 13);
            _exit(1);
        }

        else {
            pids[i] = pid;
            active++;

            if(active >= nProcessos) {
                //Tem de esperar que um filho acabe
                int status;
                pid_t ended = wait(&status);

                if(ended > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0) {

                    //grep encontrou a keyword
                    for(int j = 0; j < totalDocs; j++) {
                        if(pids[j] == ended) {
                            int idC = index->docs[j].id;
                            write(pipefd[1], &idC, sizeof(idC));
                            break;
                        }
                    }
                }
                active--;
            }
        }
    }

    for(int i = 0; i < totalDocs; i++) {
        int status;
        pid_t ended = waitpid(pids[i], &status, 0);

        if (ended > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            int idS = index->docs[i].id;
            write(pipefd[1], &idS, sizeof(idS));
        }
    }

    close(pipefd[1]); // acabou o write

    //Ler todos os IDs
    int idO;
    while(read(pipefd[0], &idO, sizeof(idO)) > 0) {
        matching_ids[(*matching_count)++] = idO;
    }

    close(pipefd[0]);
    return 1;
}

int adicionaDoc(const char *dados, DocumentIndex *index) {
    char titulo[200], autores[200], path[128];
    int ano;

    char buffer[512];
    strncpy(buffer, dados, sizeof(buffer));
    buffer[sizeof(buffer) - 1] = '\0';

    char *ptr = buffer;
    char *token;

    // Extrai título
    token = strsep(&ptr, " ");
    if (!token) { 
        fprintf(stderr, "Erro: título ausente.\n"); 
        return 1; 
    }

    strncpy(titulo, token, sizeof(titulo));

    // Extrai autores
    token = strsep(&ptr, " ");
    if (!token) { 
        fprintf(stderr, "Erro: autores ausentes.\n"); 
        return 1; 
    }

    strncpy(autores, token, sizeof(autores));

    // Extrai ano
    token = strsep(&ptr, " ");
    if (!token) { 
        fprintf(stderr, "Erro: ano ausente.\n"); 
        return 1; 
    }

    ano = atoi(token);

    // Extrai caminho do ficheiro
    token = strsep(&ptr, " ");
    if (!token) { 
        fprintf(stderr, "Erro: ficheiro ausente.\n"); 
        return 1; 
    }

    strncpy(path, token, sizeof(path));

    int novo_id;
    int ok = addDocument(index, titulo, autores, ano, path, &novo_id);
    if (ok) {
        return 0;
    } else {
        fprintf(stderr, "Erro ao adicionar documento.\n");
        return 1;
    }
}