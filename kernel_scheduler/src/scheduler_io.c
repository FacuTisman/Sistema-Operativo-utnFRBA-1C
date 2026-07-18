#include "scheduler_io.h"

#include "scheduler_io.h"

void* hilo_atender_io(void* arg) {
    t_io* mi_interfaz = (t_io*) arg;
    t_io_manager* manager = mi_interfaz->manager_tipo;

    while (1) {
        sem_wait(&manager->sem_peticiones);

        pthread_mutex_lock(&manager->mutex_cola);
        t_args_io* peticion = queue_pop(manager->cola_espera);
        pthread_mutex_unlock(&manager->mutex_cola);

        if (peticion == NULL) continue; 

        // Ruteamos la petición a su función específica según el tipo
        if (strcmp(mi_interfaz->tipo, "STDIN") == 0) {
            procesar_stdin(peticion, mi_interfaz->socket_io);
        } 
        else if (strcmp(mi_interfaz->tipo, "STDOUT") == 0) {
            procesar_stdout(peticion, mi_interfaz->socket_io);
        } 
        else if (strcmp(mi_interfaz->tipo, "SLEEP") == 0) {
            procesar_sleep(peticion, mi_interfaz->socket_io);
        }

        // El Despertar es común a todos. Se decide bajo mutex_conexion_memory para
        // no cruzarse con el hilo de suspensión: si éste está mandando el
        // SUSPENDER_PROCESO (o por decidirlo), acá esperamos a que termine y recién
        // entonces leemos el estado. Sin el mutex podíamos ver BLOCKED, pasar el
        // proceso a READY y que el timer lo suspenda igual con la CPU ejecutándolo.
        t_pcb* proceso = peticion->proceso;
        pthread_mutex_lock(&mutex_conexion_memory);
        bool quedo_suspendido = (proceso->estado == SUSP_BLOCKED);
        if (!quedo_suspendido) {
            // Con el mutex tomado el timer ya no puede suspenderlo: al revalidar
            // verá que dejó de estar BLOCKED.
            cambiar_estado(proceso, READY);
        }
        pthread_mutex_unlock(&mutex_conexion_memory);

        if (quedo_suspendido) {
            log_info(scheduler_logger, "## (%d) finalizó IO y pasa a SUSP. READY", proceso->pid);
            pasar_a_ready_suspend(proceso);
            // sem_post(&sem_se_aniadio_memoria);
        } else {
            log_info(scheduler_logger, "## (%d) finalizó IO y pasa a READY", proceso->pid);
            sem_post(&sem_hay_proceso_en_ready);
        }
        
        free(peticion);
    }
    return NULL;
}

void procesar_sleep(t_args_io* peticion, int socket_io) {
    int pid = peticion->proceso->pid;
    uint32_t tiempo_ms = peticion->arg1; 


    t_paquete* req_io = crear_paquete(IO_REQUEST); 
    agregar_a_paquete(req_io, &pid, sizeof(int));
    agregar_a_paquete(req_io, &tiempo_ms, sizeof(uint32_t));
    enviar_paquete(req_io, socket_io);
    eliminar_paquete(req_io);

    recibir_operacion(socket_io); // Debería ser FIN_IO
}

void procesar_stdin(t_args_io* peticion, int socket_io) {
    int pid = peticion->proceso->pid;
    uint32_t dir_logica = peticion->arg1;
    uint32_t tamanio = peticion->arg2;

    t_paquete* req_io = crear_paquete(IO_REQUEST);
    agregar_a_paquete(req_io, &pid, sizeof(int));
    agregar_a_paquete(req_io, &tamanio, sizeof(uint32_t));
    enviar_paquete(req_io, socket_io);
    eliminar_paquete(req_io);

    int cod_op = recibir_operacion(socket_io);
    if(cod_op != FIN_IO) {
        log_error(scheduler_logger, "Esperaba FIN_IO, llegó: %d", cod_op);
    }
    t_list* resp_io = recibir_paquete(socket_io);
    void* texto_ingresado = list_get(resp_io, 0);

    // Kernel Memory traduce la dir lógica a física al momento de escribir.
    t_paquete* req_mem = crear_paquete(ESCRIBIR_DATO);

    agregar_a_paquete(req_mem, &pid, sizeof(int));            // index 0
    agregar_a_paquete(req_mem, &dir_logica, sizeof(uint32_t)); // index 1
    agregar_a_paquete(req_mem, texto_ingresado, tamanio);     // index 2
    agregar_a_paquete(req_mem, &tamanio, sizeof(uint32_t));    // index 3
    
    pthread_mutex_lock(&mutex_conexion_memory);
    enviar_paquete(req_mem, conexion_memory);
    
    sem_wait(&sem_respuesta_km);
    
    pthread_mutex_unlock(&mutex_conexion_memory);
    

    
    list_destroy_and_destroy_elements(resp_io, free);
    eliminar_paquete(req_mem);
}

void procesar_stdout(t_args_io* peticion, int socket_io) {
    int pid = peticion->proceso->pid;
    uint32_t dir_logica = peticion->arg1;
    uint32_t tamanio = peticion->arg2;

    // 1. Pedimos el string a Kernel Memory (traduce lógica->física al leer)
    t_paquete* req_mem = crear_paquete(LEER_DATO);
    agregar_a_paquete(req_mem, &pid, sizeof(int));            // index 0
    agregar_a_paquete(req_mem, &dir_logica, sizeof(uint32_t)); // index 1
    agregar_a_paquete(req_mem, &tamanio, sizeof(uint32_t));    // index 2
    
    pthread_mutex_lock(&mutex_conexion_memory);

        enviar_paquete(req_mem, conexion_memory);    
        sem_wait(&sem_respuesta_km); 
        void* texto_leido = dato_leido_km;
        dato_leido_km = NULL; 
    
    pthread_mutex_unlock(&mutex_conexion_memory);


    t_paquete* req_io = crear_paquete(IO_REQUEST);
    agregar_a_paquete(req_io, &pid, sizeof(int));
    agregar_a_paquete(req_io, texto_leido, tamanio); 
    agregar_a_paquete(req_io, &tamanio, sizeof(uint32_t));
    enviar_paquete(req_io, socket_io);
    

    int codigo_io=recibir_operacion(socket_io); 
    if(codigo_io != FIN_IO) {
        log_error(scheduler_logger, "Esperaba FIN_IO, llegó: %d", codigo_io);
    }

    eliminar_paquete(req_mem);
    eliminar_paquete(req_io);
}