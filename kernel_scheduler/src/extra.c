#include "extra.h"

void* atender_cpu(void* cpu_a_atender) {
    t_cpu* cpu = (t_cpu*) cpu_a_atender;

    while (1) {
        op_code cod_op = recibir_operacion(cpu->socket_cpu);
        printf("llego: %d",cod_op);
        if (cod_op == -1) {
            log_warning(scheduler_logger, "CPU desconectada (socket %d)", cpu->socket_cpu);

            pthread_mutex_lock(&mutex_cpus);
                int socket_a_remover = cpu->socket_cpu;
                bool misma_cpu(void* elem) {
                    return ((t_cpu*)elem)->socket_cpu == socket_a_remover;
                }
                list_remove_by_condition(lista_cpus, misma_cpu);
                free(cpu);  
            pthread_mutex_unlock(&mutex_cpus);

            break;
        }

        t_pcb* proceso = buscar_proceso_por_pid(cpu->pid_ejecutandose);

        switch (cod_op) {
            case SYSCALL_IO_SLEEP: {
                int ms = recibir_int(cpu->socket_cpu);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: SLEEP", proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);
                manejar_io(proceso, "SLEEP", ms);
                break;
            }

            case SYSCALL_IO_STDIN: {
                int tamanio = recibir_int(cpu->socket_cpu);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: STDIN", proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);
                manejar_io(proceso, "STDIN", tamanio);
                break;
            }

            case SYSCALL_IO_STDOUT: {
                int tamanio = recibir_int(cpu->socket_cpu);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: STDOUT", proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);
                manejar_io(proceso, "STDOUT", tamanio);
                break;
            }

            case SYSCALL_MUTEX_CREATE: {
                char* nombre = recibir_string(cpu->socket_cpu);
                syscall_mutex_create(nombre);
                free(nombre);
                break;
            }

            case SYSCALL_MUTEX_LOCK: {
                char* nombre = recibir_string(cpu->socket_cpu);
                syscall_mutex_lock(proceso, nombre);
                free(nombre);
                break;
            }

            case SYSCALL_MUTEX_UNLOCK: {
                char* nombre = recibir_string(cpu->socket_cpu);
                syscall_mutex_unlock(proceso, nombre);
                free(nombre);
                break;
            }

            case SYSCALL_EXIT: {
                log_info(scheduler_logger, "## (%d) finalizó su ejecución con motivo de EXIT", proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);
                finalizar_proceso(proceso);
                break;
            }

            case FIN_QUANTUM: {
                log_info(scheduler_logger, "## (%d) - Desalojado por fin de quantum", proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;

                pthread_mutex_lock(&mutex_ready);
                    cambiar_estado(proceso, READY);
                pthread_mutex_unlock(&mutex_ready);

                sem_post(&sem_cpu_libre);
                sem_post(&sem_hay_proceso_en_ready);
                break;
            }
            case -1:
                log_info(scheduler_logger, "CPU desconectada (socket %d)", cpu->socket_cpu);
                pthread_mutex_lock(&mutex_cpus);
                int socket_a_remover = cpu->socket_cpu;
                bool misma_cpu(void* elem) {
                    return ((t_cpu*)elem)->socket_cpu == socket_a_remover;
                }
                list_remove_by_condition(lista_cpus, misma_cpu);
                free(cpu);  
            pthread_mutex_unlock(&mutex_cpus);

            default:
                log_warning(scheduler_logger, "Operación desconocida recibida de CPU: %d", cod_op);
                break;
        }
    }

    return NULL;
}