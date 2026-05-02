#include "planificador.h"

t_queue *cola_new = queue_create();
t_queue *cola_ready = queue_create();
t_queue *cola_running = queue_create();
t_queue *cola_blocked = queue_create();
t_queue *cola_blocked_susp = queue_create();
t_queue *cola_ready_susp = queue_create();
t_queue *cola_exit = queue_create();

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;


void cambiar_estado(t_pcb *proceso, t_estado nuevo_estado)
{
    t_estado estado_anterior = proceso->estado;
    proceso->estado = nuevo_estado;

    t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
    queue_push(cola_destino, proceso);

    log_info(logger, "%d pasa de estado %s a estado %s", proceso->pid, nombre_estado(estado_anterior), nombre_estado(nuevo_estado); // pasar el enum a string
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
        return cola cola_ready_susp;
    case EXIT:
        return cola_exit;
    default:
        return NULL;
    }
}

t_pcb *seleccionar_algoritmo(t_algoritmo) //el path trae el algoritmo?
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


char* nombre_estado(t_estado * estado){
    switch (estado)
    {
    case NEW:
        return "NEW";
        break;
    case READY:
        return "READY";
        break;
    case RUNNING:
       return "RUNNING";
        break;
    case BLOCKED:
       return "BLOCKED";
        break;
    case SUSP_BLOCKED:
       return "SUSP_BLOCKED";
        break;
    case SUSP_READY:
        return "SUSP_READY"
    default:
        log_error(logger, "NO SE ENCONTRO ESTADO");
        break;
    }

}


void planificador_corto_plazo
{
    while (1)
    { // hay que cambiar este while para que se ejecute cuando solo tenga algo para hacer
        // Compruebo si hay procesos en ready, si no hay salgo
        if list_is_empty (cola_ready) 
            continue;

        t_cpu *cpu = obtener_cpu_libre(); // esta cpu la debo buscar solo si paso de ready a running.
        if (cpu==NULL) 
            continue;

        t_pcb* proceso=seleccionar_algoritmo();
        

        
        cambiar_estado(proceso, EXEC);

        send(cpu->socket, &proceso->pid, sizeof(int), 0);
        cpu->ocupada = 1;
        cpu->pid_ejecutandoce = proceso->pid;
    }
}

t_cpu* obtener_cpu_libre(){
    return list_find(lista_cpus, estado_ocupacion==0);
}