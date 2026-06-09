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


void crear_proceso(char* path, int prioridad){
    t_pcb* proceso= malloc(sizeof(t_pcb));
    proceso->pid= asignar_pid();
    proceso->path_instrucciones=strdup(path); //direccion archivo pseudocodigo
    proceso->prioridad=prioridad; //la syscall INIT_PROC tiene la prio 
    proceso->socket_cpu= -1; //todavia no esta conectado
    proceso->estado=NEW;
    proceso->cantidad_bloqueos=0;

    log_info(scheduler_logger,
            "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);


//puede que haya que poner semaforo para enviar pid y path

    int respuesta_memoria;
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_pid_y_path(proceso->pid, proceso->path_instrucciones);
        recv(conexion_memory, &respuesta_memoria, sizeof(int), MSG_WAITALL);
    pthread_mutex_unlock(&mutex_conexion_memory);

    if(respuesta_memoria == 1) {
        // RECIÉN ACÁ lo encolás, porque ya sabés que existe en Memoria
        pthread_mutex_lock(&mutex_new);
        queue_push(cola_new, proceso);
        pthread_mutex_unlock(&mutex_new);
        
        sem_post(&sem_hay_proceso_en_new);
    }
    
    
}


int asignar_pid(){
    pthread_mutex_lock(&lock_contador);
        contador++;             //region critica
    pthread_mutex_unlock(&lock_contador);

    return contador;
}

void enviar_pid_y_path(int pid, char* path_instrucciones){
    t_paquete* paquete_crear_contexto = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete_crear_contexto,&pid,sizeof(pid));
    agregar_a_paquete(paquete_crear_contexto,path_instrucciones,strlen(path_instrucciones)+1);
    enviar_paquete(paquete_crear_contexto, conexion_memory);
    eliminar_paquete(paquete_crear_contexto);
}