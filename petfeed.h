#ifndef PETFEED_H
#define PETFEED_H
#include <pthread.h>
#include <time.h>
#define MAX 32
#define FILA 64
typedef struct { int hora, minuto, gramas, dia; } Horario;
typedef struct { int tipo, gramas; } Evento;
extern pthread_mutex_t mutex;
extern pthread_cond_t cond;
extern int ativo, estoque, capacidade, limite, intervalo, total, inicio, quantidade;
extern Horario horarios[MAX];
extern Evento fila[FILA];
int carregar(void);
int salvar(void);
void registrar(const char *tipo, int valor);
int enfileirar(int tipo, int gramas);
void *monitorar(void *arg);
void *atuar(void *arg);
#endif
