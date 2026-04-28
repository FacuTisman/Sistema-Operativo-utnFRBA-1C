#include "inicial.h"
#include <pthread.h>
#include <semaphore.h>
#include <commons/collections/queue.h>

t_queue* cola_new;
t_queue* cola_ready;
t_queue* cola_running; // no se si esta bien
t_queue* cola_blocked;
t_queue* cola_blocked_susp;
t_queue* cola_ready_susp;
t_queue* cola_exit; // no se si esta bien

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus  = PTHREAD_MUTEX_INITIALIZER;

void cambiar_a_ready(t_pcb*,t_estado);
t_queue* obtener_cola_destino(t_estado);