#include "planificador.h"

t_queue *cola_new = NULL;
t_queue *cola_ready = NULL;
t_queue *cola_running = NULL;
t_queue *cola_blocked = NULL;
t_queue *cola_blocked_susp = NULL;
t_queue *cola_ready_susp = NULL;
t_queue *cola_exit = NULL;

sem_t sem_hay_proceso_en_new;
sem_t sem_cpu_libre;

t_list* lista_cpus;

pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;

void inicializar_planificadores(void){
    cola_new          = queue_create();
    cola_ready        = queue_create();
    cola_blocked      = queue_create();
    cola_blocked_susp = queue_create();
    cola_ready_susp   = queue_create();
    cola_exit         = queue_create();

    lista_cpus = list_create();

    sem_init(&sem_hay_proceso_en_new, 0, 0);
    sem_init(&sem_cpu_libre,          0, 0);

    iniciar_planificador_LP();
    //iniciar_planificador_MP();
    //iniciar_panificador_CP();
}

void iniciar_planificador_LP(){
    pthread_t hilo_largo_plazo;
	pthread_create(&hilo_largo_plazo, NULL,(void *) planificador_largo_plazo, NULL);
	pthread_detach(hilo_largo_plazo);  
}

char* nombre_estado(t_estado estado) {
    switch (estado) {
        case NEW:          return "NEW";
        case READY:        return "READY";
        case RUNNING:      return "RUNNING";
        case BLOCKED:      return "BLOCKED";
        case SUSP_BLOCKED: return "SUSP_BLOCKED";
        case SUSP_READY:   return "SUSP_READY";
        case EXIT:         return "EXIT";
        default:           return "DESCONOCIDO";
    }
}


void cambiar_estado(t_pcb *proceso, t_estado nuevo_estado)
{
    t_estado estado_anterior = proceso->estado;
    proceso->estado = nuevo_estado;

    t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
    if (cola_destino!= NULL){
        queue_push(cola_destino, proceso);
    }

    log_info(scheduler_logger, " (%d) pasa de estado %s a estado %s", proceso->pid, nombre_estado(estado_anterior), nombre_estado(nuevo_estado)); // pasar el enum a string
}


t_queue *obtener_cola_destino(t_estado estado)
{
    switch (estado)
    {
    case READY:
        return cola_ready;
    case RUNNING:
        return cola_running;
    case BLOCKED:
        return cola_blocked;
    case SUSP_BLOCKED:
        return cola_blocked_susp;
    case SUSP_READY:
        return cola_ready_susp;
    case EXIT:
        return cola_exit;
    default:
        return NULL;
    }
}




void* planificador_largo_plazo(void* arg) {
    while (1) {
        // Espera hasta que haya un proceso en la cola de new
        sem_wait(&sem_hay_proceso_en_new);

        pthread_mutex_lock(&mutex_new); // busca el proceso y bloquea que no entre otro proceso
            t_pcb* proceso = queue_pop(cola_new); //region critica
        pthread_mutex_unlock(&mutex_new); // desbloquea

        if (proceso == NULL)   // por las dudas
            continue;

        // NEW → READY 
        pthread_mutex_lock(&mutex_ready);
            cambiar_estado(proceso, READY);
        pthread_mutex_unlock(&mutex_ready);

        // Avisamos al corto plazo que hay algo nuevo en READY
        sem_post(&sem_cpu_libre);
    }
    return NULL;
}

/*
t_pcb *seleccionar_algoritmo(t_algoritmo algoritmo) //el path trae el algoritmo?
{
    switch (algoritmo) // algoritmo debe ser un enum?
    {
    case FIFO: 
    case RR:
        return queue_pop(cola_ready);

    case CMN:
        return seleccionar_proceso_cmn();
    }
}

t_queue* seleccionar_proceso_cmn(){
    queue_pop(cola_ready);
}


void planificador_corto_plazo()
{
    while (1)
    { // hay que cambiar este while para que se ejecute cuando solo tenga algo para hacer
        // Compruebo si hay procesos en ready, si no hay salgo
        if (list_is_empty (cola_ready)){
            continue;
        }
        t_cpu *cpu = obtener_cpu_libre(); // esta cpu la debo buscar solo si paso de ready a running.
        if (cpu==NULL) 
            continue;

        t_pcb* proceso=seleccionar_algoritmo();
        

        
        cambiar_estado(proceso, RUNNING);

        send(cpu->socket, &proceso->pid, sizeof(int), 0);
        cpu->ocupada = 1;
        cpu->pid_ejecutandoce = proceso->pid;
    }
}

t_cpu* obtener_cpu_libre(){
    return list_find(lista_cpus, estado_ocupacion==0);
}
*/