#include "planificador.h"

t_queue* cola_new = queue_create();
t_queue* cola_ready = queue_create();
t_queue* cola_running = queue_create();
t_queue* cola_blocked = queue_create();
t_queue* cola_blocked_susp = queue_create();
t_queue* cola_ready_susp = queue_create();
t_queue* cola_exit = queue_create();

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus  = PTHREAD_MUTEX_INITIALIZER;

void cambiar_estado(t_queue* cola ,t_estado estadoACambiar){
    t_pcb* proceso =queue_pop(cola);
    proceso->estado= estadoACambiar;
    t_queue* cola_destino=obtener_cola_destino(estadoACambiar)
}
t_queue* obtener_cola_destino(t_estado estado){
    switch(estado){
        case READY: return cola_ready;
        case RUNNING: return cola_running;
        case BLOCKED: return cola_blocked;
        case SUSP_BLOCKED: return cola_blocked_susp;
        case SUSP_READY: return cola cola_ready_susp;
        case EXIT: return cola_exit;
        default: return NULL;
    }
}