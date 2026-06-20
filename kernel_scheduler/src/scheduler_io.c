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

        // El Despertar es común a todos
        t_pcb* proceso = peticion->proceso;
        if (proceso->estado == SUSP_BLOCKED) {
            pasar_a_ready_suspend(proceso);
            sem_post(&sem_se_aniadio_memoria);
        } else {
            cambiar_estado(proceso, READY);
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
    
    t_list* resp = recibir_paquete(socket_io);
    list_destroy_and_destroy_elements(resp, free);
}

void procesar_stdin(t_args_io* peticion, int socket_io) {
    int pid = peticion->proceso->pid;
    uint32_t dir_fisica = peticion->arg1;
    uint32_t tamanio = peticion->arg2;

    t_paquete* req_io = crear_paquete(IO_REQUEST); 
    agregar_a_paquete(req_io, &pid, sizeof(int));
    agregar_a_paquete(req_io, &tamanio, sizeof(uint32_t));
    enviar_paquete(req_io, socket_io);
    eliminar_paquete(req_io);

    int cod_op recibir_operacion(socket_io); 
    if(cod_op != FIN_IO) {
        log_error(logger_cpu, "Esperaba FIN_IO, llegó: %d", cod_op);
    }
    t_list* resp_io = recibir_paquete(socket_io);
    void* texto_ingresado = list_get(resp_io, 0); 

    t_paquete* req_mem = crear_paquete(ESCRIBIR_DATO);
    
    agregar_a_paquete(req_mem, &dir_fisica, sizeof(uint32_t));    
    agregar_a_paquete(req_mem, texto_ingresado, tamanio);         
    agregar_a_paquete(req_mem, &tamanio, sizeof(uint32_t));       
    
    
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_paquete(req_mem, conexion_memory);
        recibir_operacion(conexion_memory); // MEMORIA_ESCRITA
        t_list* resp_mem = recibir_paquete(conexion_memory); // vaciamos buffer
        list_destroy_and_destroy_elements(resp_mem, free);
    pthread_mutex_unlock(&mutex_conexion_memory);

    
    list_destroy_and_destroy_elements(resp_io, free);
    eliminar_paquete(req_mem);
}

void procesar_stdout(t_args_io* peticion, int socket_io) {
    int pid = peticion->proceso->pid;
    uint32_t dir_fisica = peticion->arg1;
    uint32_t tamanio = peticion->arg2;

    // 1. Pedimos el string a Kernel Memory
    t_paquete* req_mem = crear_paquete(LEER_DATO);
    // Siguiendo el protocolo exacto de tu Kernel Memory:
    agregar_a_paquete(req_mem, &dir_fisica, sizeof(uint32_t)); // index 0
    agregar_a_paquete(req_mem, &tamanio, sizeof(uint32_t));    // index 1
    
    pthread_mutex_lock(&mutex_conexion_memory);
    enviar_paquete(req_mem, conexion_memory);
    

    int cod_op = recibir_operacion(conexion_memory); 
    if(cod_op != MEMORIA_LEIDA){
        log_error(logger_cpu, "Esperaba MEMORIA_LEIDA, llegó: %d", cod_op);
    }
    t_list* resp_mem = recibir_paquete(conexion_memory);
    void* texto_leido = list_get(resp_mem, 0);
    pthread_mutex_unlock(&mutex_conexion_memory);


    t_paquete* req_io = crear_paquete(IO_REQUEST);
    agregar_a_paquete(req_io, &pid, sizeof(int));
    agregar_a_paquete(req_io, texto_leido, tamanio); 
    enviar_paquete(req_io, socket_io);
    

    int codigo_io=recibir_operacion(socket_io); 
    if(codigo_io != FIN_IO) {
        log_error(logger_cpu, "Esperaba FIN_IO, llegó: %d", cod_op);
    }
    t_list* resp_io = recibir_paquete(socket_io); 
    list_destroy_and_destroy_elements(resp_io, free);

    list_destroy_and_destroy_elements(resp_mem, free);
    eliminar_paquete(req_mem);
    eliminar_paquete(req_io);
}