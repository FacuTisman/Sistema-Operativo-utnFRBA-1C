#include "scheduler_io.h"

void* hilo_atender_io(void* arg) {
    t_args_io* args   = (t_args_io*) arg;
    t_pcb*     proceso = args->proceso;
    t_io*      io      = args->io;
    int        param   = args->param; // tiempo sleep, cadena de caracteres, 
    free(args);

    // Enviar el pedido al módulo IO (PID + parámetro)
    // El protocolo exacto depende de lo que acuerden con el módulo IO
    t_paquete* paquete = crear_paquete(IO_REQUEST);
    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    agregar_a_paquete(paquete, &param, sizeof(int));
    enviar_paquete(paquete, io->socket_io);
    eliminar_paquete(paquete);

    // Esperar respuesta del módulo IO (bloquea este hilo, no el planificador)
    op_code respuesta = recibir_operacion(io->socket_io);
    // respuesta == IO_FINALIZADA (el op_code que definan)
    if(respuesta!=FIN_IO){
        log_error(scheduler_logger,"Se obtuvo una operacion desconocida");
        perror("Se obtuvo una operacion desconocida");
    }
    
    log_info(scheduler_logger, "## (%d) finalizó IO y pasa a READY / SUSP. READY",
             proceso->pid);

    // BLOCKED → READY

    cambiar_estado(proceso, READY);

    sem_post(&sem_hay_proceso_en_ready);

    return NULL;
}