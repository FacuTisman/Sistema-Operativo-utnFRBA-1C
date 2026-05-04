#include "inicial.h"
#include "planificador.h"

t_log* scheduler_logger;
t_config* scheduler_config;

int server_kernel_scheduler;
pthread_mutex_t lock_contador= PTHREAD_MUTEX_INITIALIZER;
int contador=-1;
int conexion_memory=-1;

char* ip_memory;
char* puerto_escucha;
char* archivo_config;
char* puerto_kernel_memory;


void crear_proceso(char* path){
    t_pcb* proceso= malloc(sizeof(t_pcb));
    proceso->pid= asignar_pid();
    proceso->path_instrucciones=strdup(path);
    proceso->prioridad=0; //no se si esta bien
    proceso->socket_cpu= -1; //todavia no esta conectado
    proceso->estado=NEW;

    log_info(scheduler_logger,
            "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);
    
//supongo que crea paquete para darle a kernel_memory(pag 15 "Creacion de proceso")
    enviar_contexto(proceso->pid, proceso->path_instrucciones); 
    
    pthread_mutex_lock(&mutex_new);
        queue_push(cola_new, proceso);
    pthread_mutex_unlock(&mutex_new);
    
    log_info(scheduler_logger,"llegue aca");
}


int asignar_pid(){
    pthread_mutex_lock(&lock_contador);
        contador++;             //region critica
    pthread_mutex_unlock(&lock_contador);

    return contador;
}

void enviar_contexto(int pid, char* path_instrucciones){
    t_paquete* paquete_crear_contexto = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete_crear_contexto,&pid,sizeof(pid));
    agregar_a_paquete(paquete_crear_contexto,path_instrucciones,strlen(path_instrucciones)+1);
    enviar_paquete(paquete_crear_contexto, conexion_memory);

}