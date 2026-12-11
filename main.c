#include "petfeed.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
/* Leitura de uma linha completa, rejeitando entradas fora do formato. */
static int ler(const char *texto,int min,int max) {
    char s[100],*fim; long n;
    printf("%s",texto); fflush(stdout);
    if(!fgets(s,sizeof s,stdin)) return -2;
    if(!strchr(s,'\n') && !feof(stdin)) { int c; while((c=getchar())!='\n' && c!=EOF) {} return -1; }
    errno=0; n=strtol(s,&fim,10);
    if(errno || fim==s || (*fim!='\n' && *fim!='\0') || n<min || n>max) return -1;
    return (int)n;
}
static void erro(void) { pthread_mutex_lock(&mutex); registrar("ENTRADA_INVALIDA",0); pthread_mutex_unlock(&mutex); puts("Entrada invalida."); }
static void estado(void) {
    printf("Estoque: %d/%d g | Alerta: %d g | Intervalo: %d s | Fila: %d\n",estoque,capacidade,limite,intervalo,quantidade);
    for(int i=0;i<total;i++) printf("%d. %02d:%02d - %d g\n",i+1,horarios[i].hora,horarios[i].minuto,horarios[i].gramas);
}
int main(void) {
    umask(0077);
    if(!carregar()) { registrar("CONFIG_INVALIDA",0); fputs("Configuracao invalida.\n",stderr); return 1; }
    pthread_t monitor, atuador;
    if(pthread_create(&atuador,NULL,atuar,NULL)!=0) return 1;
    if(pthread_create(&monitor,NULL,monitorar,NULL)!=0) { pthread_mutex_lock(&mutex); ativo=0; pthread_cond_broadcast(&cond); pthread_mutex_unlock(&mutex); pthread_join(atuador,NULL); return 1; }
    pthread_mutex_lock(&mutex); registrar("INICIO",estoque); pthread_mutex_unlock(&mutex);
    for(;;) {
        puts("\n==== PETFEED ====\n1. Estado\n2. Cadastrar horario\n3. Alterar horario\n4. Remover horario\n5. Liberar racao\n6. Reabastecer\n7. Historico\n0. Sair");
        int op=ler("Opcao: ",0,7); if(op==-2 || op==0) break; if(op<0) { erro(); continue; }
        int idx=-1,h=-1,m=-1,g=-1;
        if(op==3 || op==4) { pthread_mutex_lock(&mutex); estado(); pthread_mutex_unlock(&mutex); idx=ler("Numero do horario: ",1,MAX)-1; if(idx<0) { erro(); continue; } }
        if(op==2 || op==3) { h=ler("Hora (0-23): ",0,23); m=ler("Minuto (0-59): ",0,59); g=ler("Gramas: ",1,capacidade); if(h<0||m<0||g<0) { erro(); continue; } }
        if(op==5) { g=ler("Gramas: ",1,capacidade); if(g<0) { erro(); continue; } }
        pthread_mutex_lock(&mutex);
        registrar("COMANDO",op);
        if(op==1) estado();
        else if(op==2 || op==3 || op==4) {
            int ok=(op==2?total<MAX:idx<total);
            if(op!=4) for(int i=0;i<total;i++) if(i!=idx && horarios[i].hora==h && horarios[i].minuto==m) ok=0;
            if(!ok) { puts("Horario invalido, duplicado ou limite atingido."); registrar("HORARIO_NEGADO",0); }
            else {
                if(op==2) horarios[total++]=(Horario){h,m,g,0};
                if(op==3) { int dia=horarios[idx].hora==h && horarios[idx].minuto==m?horarios[idx].dia:0; horarios[idx]=(Horario){h,m,g,dia}; }
                if(op==4) { for(int i=idx;i<total-1;i++) horarios[i]=horarios[i+1]; total--; }
                if(salvar()) { puts("Horarios atualizados."); registrar("HORARIO_ATUALIZADO",op); } else { puts("Falha ao salvar; alteracao apenas em memoria."); registrar("ERRO_CONFIG",0); }
            }
        } else if(op==5 || op==6) { if(enfileirar(op==5?2:3,op==5?g:capacidade)) puts("Evento enviado."); else puts("Fila cheia."); }
        else if(op==7) { FILE *f=fopen("eventos.log","r"); if(f) { char linha[256]; while(fgets(linha,sizeof linha,f)) fputs(linha,stdout); fclose(f); } else perror("log"); }
        pthread_mutex_unlock(&mutex);
    }
    pthread_mutex_lock(&mutex); ativo=0; pthread_cond_broadcast(&cond); pthread_mutex_unlock(&mutex);
    pthread_join(monitor,NULL); pthread_join(atuador,NULL);
    registrar("FIM",estoque); pthread_cond_destroy(&cond); pthread_mutex_destroy(&mutex); puts("Sistema encerrado."); return 0;
}
