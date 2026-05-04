// planificador.h
#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include "inicial.h"
#include <pthread.h>
#include <semaphore.h>
#include <commons/collections/queue.h>


extern t_queue* cola_new;
extern t_queue* cola_ready;
extern t_queue* cola_blocked;
extern t_queue* cola_blocked_susp;
extern t_queue* cola_ready_susp;
extern t_queue* cola_exit;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_cpus;

extern sem_t sem_hay_proceso_en_new;
extern sem_t sem_cpu_libre;

extern t_list* lista_cpus;

typedef enum {
    RR,
    FIFO,
    CMN
}t_algoritmo;
void cambiar_estado(t_pcb*, t_estado);
t_queue* obtener_cola_destino(t_estado);
char* nombre_estado(t_estado);
void* planificador_largo_plazo(void*);
void inicializar_planificadores(void);
t_queue* seleccionar_proceso_cmn();


void iniciar_planificador_LP();
// void iniciar_planificador_MP();
// void iniciar_panificador_CP();


#endif
