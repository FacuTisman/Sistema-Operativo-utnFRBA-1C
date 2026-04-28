#include "inicial.h"
#include "planificador.h"

t_log* scheduler_logger;
t_config* scheduler_config;
int server_kernel_scheduler;
pthread_mutex_t lock_contador;
int contador=-1;

void crear_proceso(char* path){
    t_pcb* proceso= malloc(sizeof(t_pcb));
    proceso->pid= asignar_pid();
    proceso->path_instrucciones=path;
    proceso->prioridad=0; //no se si esta bien
    proceso->socket_cpu= -1; //todavia no esta conectado
    proceso->contexto= NULL; //lo hace el kernel memory
    proceso->estado=NEW;

    
//supongo que crea paquete para darle a kernel_memory(pag 15 "Creacion de proceso")
    enviar_contexto(pid,path_instrucciones); 

//proceso creado
    log_info(scheduler_logger,"(%d) Se crea el proceso - Estado: NEW", proceso->pid);

    queue_push(cola_new,proceso);
    
}

int asignar_pid(){
    pthread_mutex_lock(&lock_contador);
        contador++;             //region critica
    pthread_mutex_unlock(&lock_contador);

    return contador;
}

void enviar_contexto(int pid, char* path_instrucciones){
//nohice

}