#include <pthread.h>
#include <semaphore.h>
#include <commons/collections/queue.h>

t_queue* COLA_NEW;
t_queue* COLA_READY;
t_queue* COLA_RUNNING;
t_queue* COLA_BLOCKED;
t_queue* COLA_BLOCKED_SUSP;
t_queue* COLA_READY_SUSP;
t_queue* COLA_EXIT;

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus  = PTHREAD_MUTEX_INITIALIZER;
