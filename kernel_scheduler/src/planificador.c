#include "inicial.h"

t_queue* COLA_NEW;
t_queue* COLA_READY;
t_queue* COLA_RUNNING;

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus  = PTHREAD_MUTEX_INITIALIZER;


