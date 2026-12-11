#define _POSIX_C_SOURCE 200809L
#include "petfeed.h"
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
int ativo=1, estoque, capacidade, limite, intervalo, total, inicio, quantidade;
Horario horarios[MAX];
Evento fila[FILA];
/* As funções de estado e fila são chamadas com o mutex adquirido. */
void registrar(const char *tipo, int valor) {
    FILE *f=fopen("eventos.log","a");
    if (!f) { perror("eventos.log"); return; }
    time_t agora=time(NULL); struct tm t; char data[32];
    localtime_r(&agora,&t); strftime(data,sizeof data,"%Y-%m-%d %H:%M:%S",&t);
    fprintf(f,"%s | %s | %d\n",data,tipo,valor);
    if (fclose(f)!=0) perror("log");
}
int carregar(void) {
    FILE *f=fopen("config.txt","r"); if(!f) return 0;
    int ok=fscanf(f,"%d %d %d %d %d",&capacidade,&estoque,&limite,&intervalo,&total)==5;
    if(!ok || capacidade<1 || capacidade>100000 || estoque<0 || estoque>capacidade || limite<0 || limite>capacidade || intervalo<1 || intervalo>30 || total<0 || total>MAX) { fclose(f); return 0; }
    for(int i=0;i<total;i++) {
        Horario *h=&horarios[i];
        if(fscanf(f,"%d %d %d %d",&h->hora,&h->minuto,&h->gramas,&h->dia)!=4 || h->hora<0 || h->hora>23 || h->minuto<0 || h->minuto>59 || h->gramas<1 || h->gramas>capacidade || h->dia<0) { fclose(f); return 0; }
        for(int j=0;j<i;j++) if(horarios[j].hora==h->hora && horarios[j].minuto==h->minuto) { fclose(f); return 0; }
    }
    fclose(f); return 1;
}
int salvar(void) {
    FILE *f=fopen("config.tmp","w"); if(!f) return 0;
    int ok=fprintf(f,"%d %d %d %d %d\n",capacidade,estoque,limite,intervalo,total)>=0;
    for(int i=0;i<total;i++) { Horario h=horarios[i]; if(fprintf(f,"%d %d %d %d\n",h.hora,h.minuto,h.gramas,h.dia)<0) ok=0; }
    if(fclose(f)!=0) ok=0;
    if(ok && rename("config.tmp","config.txt")==0) return 1;
    remove("config.tmp"); return 0;
}
int enfileirar(int tipo,int gramas) {
    if(quantidade==FILA) { registrar("FILA_CHEIA",gramas); return 0; }
    fila[(inicio+quantidade)%FILA]=(Evento){tipo,gramas}; quantidade++;
    registrar(tipo==1?"FILA_AUTOMATICA":tipo==2?"FILA_MANUAL":"FILA_REABASTECER",gramas);
    pthread_cond_broadcast(&cond); return 1;
}
void *monitorar(void *arg) {
    (void)arg; pthread_mutex_lock(&mutex);
    while(ativo) {
        time_t agora=time(NULL); struct tm t; localtime_r(&agora,&t);
        int dia=(t.tm_year+1900)*1000+t.tm_yday;
        for(int i=0;i<total;i++) {
            Horario *h=&horarios[i];
            if(h->hora==t.tm_hour && h->minuto==t.tm_min && h->dia!=dia && enfileirar(1,h->gramas)) {
                h->dia=dia;
                if(!salvar()) registrar("ERRO_CONFIG",0);
            }
        }
        /* Espera temporizada, sem consulta contínua da CPU. */
        struct timespec prazo; clock_gettime(CLOCK_REALTIME,&prazo); prazo.tv_sec+=intervalo;
        while(ativo && pthread_cond_timedwait(&cond,&mutex,&prazo)==0) {}
    }
    pthread_mutex_unlock(&mutex); return NULL;
}
void *atuar(void *arg) {
    (void)arg; pthread_mutex_lock(&mutex);
    while(ativo || quantidade) {
        while(ativo && !quantidade) pthread_cond_wait(&cond,&mutex);
        if(!quantidade) break;
        Evento e=fila[inicio]; inicio=(inicio+1)%FILA; quantidade--;
        if(e.tipo==3) { estoque=capacidade; registrar("REABASTECIDO",estoque); printf("\n[PetFeed] Reservatorio reabastecido.\n"); }
        else if(e.gramas>estoque) { registrar("RACAO_INSUFICIENTE",e.gramas); printf("\n[PetFeed] Racao insuficiente.\n"); }
        else { estoque-=e.gramas; registrar(e.tipo==1?"LIBERACAO_AUTOMATICA":"LIBERACAO_MANUAL",e.gramas); printf("\n[PetFeed] %d g liberados (%s).\n",e.gramas,e.tipo==1?"automatica":"manual"); }
        if(estoque<=limite) { registrar("ESTOQUE_BAIXO",estoque); printf("[PetFeed] Alerta: estoque baixo (%d g).\n",estoque); }
        if(!salvar()) registrar("ERRO_CONFIG",0);
        fflush(stdout);
    }
    pthread_mutex_unlock(&mutex); return NULL;
}
