#include "scheduler_io.h"

#include "scheduler_io.h"

void* hilo_atender_io(void* arg) {
    t_io* mi_interfaz = (t_io*) arg;
    t_io_manager* manager = mi_interfaz->manager_tipo;

    while (1) {
        // 1. Duerme hasta que le dejen un paquete en su mostrador
        sem_wait(&manager->sem_peticiones);

        // 2. Saca el paquete de la cola compartida
        pthread_mutex_lock(&manager->mutex_cola);
        t_args_io* peticion = queue_pop(manager->cola_espera);
        pthread_mutex_unlock(&manager->mutex_cola);

        if (peticion == NULL) continue; // Por seguridad

        t_pcb* proceso = peticion->proceso;
        int param = peticion->param;
        free(peticion); // Liberamos la caja

        // 3. Trabaja: Manda a ejecutar a la I/O física conectada a este hilo
        t_paquete* paquete = crear_paquete(IO_REQUEST); // O el opcode que maneje tu IO
        agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
        agregar_a_paquete(paquete, &param, sizeof(int));
        enviar_paquete(paquete, mi_interfaz->socket_io);
        eliminar_paquete(paquete);

        // 4. Espera que la I/O termine su tiempo físico
        op_code respuesta = recibir_operacion(mi_interfaz->socket_io);
        if(respuesta != FIN_IO) {
            log_error(scheduler_logger,"Se obtuvo una operacion desconocida");
        }
        
        log_info(scheduler_logger, "## (%d) finalizó IO", proceso->pid);

        // 5. El Despertar: Reubicación según lo que haya hecho el PMP
        if (proceso->estado == SUSP_BLOCKED) {
            log_info(scheduler_logger, "El proceso %d estaba suspendido. Pasa a SUSP_READY", proceso->pid);
            pasar_a_ready_suspend(proceso);
            sem_post(&sem_se_aniadio_memoria);
        } else {
            cambiar_estado(proceso, READY);
            sem_post(&sem_hay_proceso_en_ready);
        }
    }

    return NULL;
}