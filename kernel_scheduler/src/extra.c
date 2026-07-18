#include "extra.h"

void* atender_cpu(void* cpu_a_atender) {
    t_cpu* cpu = (t_cpu*) cpu_a_atender;

    while (1) {
        op_code cod_op = recibir_operacion(cpu->socket_cpu);
        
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
                t_list* paquete = recibir_paquete(cpu->socket_cpu);
                int* tiempo = list_get(paquete,0);

                int ms = *tiempo;
                list_destroy_and_destroy_elements(paquete,free); 

                log_info(scheduler_logger, "## (%d) - Solicitó syscall: SLEEP", proceso->pid);
                desalojar_cpu(cpu);
                manejar_io(proceso, "SLEEP", ms, 0);
                break;
            }

            case SYSCALL_IO_STDIN: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                uint32_t* dir_log = list_get(datos, 0);
                uint32_t* tamanio    = list_get(datos, 1);

                uint32_t dir_logica = *dir_log;
                uint32_t tam= *tamanio;
                list_destroy_and_destroy_elements(datos,free);

                log_info(scheduler_logger, "## (%d) - Solicitó syscall: STDIN", proceso->pid);

                desalojar_cpu(cpu);

                manejar_io(proceso, "STDIN", dir_logica, tam);

                
            
                break;
            }

            case SYSCALL_IO_STDOUT: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                uint32_t* dir_log = list_get(datos, 0);
                uint32_t* tamanio    = list_get(datos, 1);

                uint32_t dir_logica = *dir_log;
                int tam = *tamanio;
                list_destroy_and_destroy_elements(datos,free);

                log_info(scheduler_logger, "## (%d) - Solicitó syscall: STDOUT", proceso->pid);
                desalojar_cpu(cpu);

                manejar_io(proceso, "STDOUT",dir_logica, tam);
                
                break;
            }

            case SYSCALL_MUTEX_CREATE: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                char* nombre=list_get(datos,0);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: MUTEX_CREATE", proceso->pid);
                syscall_mutex_create(nombre);
                list_destroy_and_destroy_elements(datos,free); 
                break;
            }

            case SYSCALL_MUTEX_LOCK: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                char* nombre=list_get(datos,0);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: MUTEX_LOCK", proceso->pid);
                syscall_mutex_lock(proceso, nombre);
f
                t_paquete* paquete_estado = crear_paquete(SYSCALL_MUTEX_LOCK);
                agregar_a_paquete(paquete_estado, &proceso->estado, sizeof(int));
                enviar_paquete(paquete_estado, cpu->socket_cpu);
                eliminar_paquete(paquete_estado);

                if(proceso->estado==BLOCKED){
                    desalojar_cpu(cpu);
                }
                list_destroy_and_destroy_elements(datos,free); 
                break;
            }

            case SYSCALL_MUTEX_UNLOCK: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                char* nombre=list_get(datos,0);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: MUTEX_UNLOCK", proceso->pid);
                syscall_mutex_unlock(proceso, nombre);
                list_destroy_and_destroy_elements(datos,free); 
                break;
            }
            case SYSCALL_MEM_ALLOC:{
                int respuesta;
                t_list* paquete=recibir_paquete(cpu->socket_cpu);
                int id = *((int *)list_get(paquete,0));
                int tamanio = *((int*)list_get(paquete,1));
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: MEM_ALLOC", proceso->pid);
                pthread_mutex_lock(&mutex_conexion_memory);
                    mandar_info_segmento_memory(tamanio, id, cpu->pid_ejecutandose);
                    sem_wait(&sem_respuesta_km);
                    respuesta = respuesta_km;
                pthread_mutex_unlock(&mutex_conexion_memory);
                list_destroy_and_destroy_elements(paquete,free);
                if(respuesta==2){
                    // desaloja CPUs, espera confirmación, etc.
                    log_info(scheduler_logger,"## Inicio de compactación");
                    manejar_compactacion(cpu);
                   pthread_mutex_lock(&mutex_conexion_memory);
                        mandar_info_segmento_memory(tamanio, id, cpu->pid_ejecutandose);
                        sem_wait(&sem_respuesta_km);
                        respuesta = respuesta_km;
                    pthread_mutex_unlock(&mutex_conexion_memory);
                }
                if (respuesta == 1) {
                    mandar_confirmacion_a_cpu(cpu, 1);
                } else {
                    log_error(scheduler_logger,"No hubo memoria ni con compactacion");
                    finalizar_proceso_por_oom(cpu, proceso);
                }
                
                break;
                
            }
            case SYSCALL_MEM_FREE:{
                int respuesta;
                t_list* paquete= recibir_paquete(cpu->socket_cpu);
                int id = *((int *)list_get(paquete,0));

                log_info(scheduler_logger, "## (%d) - Solicitó syscall: MEM_FREE", proceso->pid);
                pthread_mutex_lock(&mutex_conexion_memory);
                    mandar_id_segmento_memory(id, cpu->pid_ejecutandose);
                    sem_wait(&sem_respuesta_km);
                    respuesta = respuesta_km;
                pthread_mutex_unlock(&mutex_conexion_memory);
                list_destroy_and_destroy_elements(paquete,free);

                if(respuesta==1){
                    mandar_confirmacion_a_cpu(cpu, 1);
                }else{
                    log_error(scheduler_logger,"Hubo un error al eliminar el segmento");
                    finalizar_proceso_por_oom(cpu, proceso);
                }
                
                break;
            }
            case SYSCALL_INIT_PROC: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                char* path_archivo=list_get(datos,0);
                int* prio= list_get(datos,1);

                int prioridad=*prio;

                log_info(scheduler_logger, "## (%d) - Solicitó syscall: INIT_PROC", proceso->pid);
                crear_proceso(path_archivo,prioridad);
                list_destroy_and_destroy_elements(datos,free); 
                break;
            }

            case SYSCALL_EXIT: {
                t_list* paquete_exit = recibir_paquete(cpu->socket_cpu);
                list_destroy_and_destroy_elements(paquete_exit, free);

                log_info(scheduler_logger, "## (%d) - Solicitó syscall: EXIT", proceso->pid);
                log_info(scheduler_logger, "## (%d) finalizó su ejecución con motivo de EXIT", proceso->pid);
                
                t_paquete* paquete_fin = crear_paquete(SYSCALL_EXIT);
                agregar_a_paquete(paquete_fin, &proceso->pid, sizeof(int));
                
                pthread_mutex_lock(&mutex_conexion_memory);
                    enviar_paquete(paquete_fin, conexion_memory);
                pthread_mutex_unlock(&mutex_conexion_memory);
                
                eliminar_paquete(paquete_fin);
                desalojar_cpu(cpu);
                finalizar_proceso(proceso);
                break;
            }
            case SEG_FAULT:{
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                list_destroy_and_destroy_elements(datos, free);

                log_info(scheduler_logger, "## (%d) finalizó su ejecución con motivo de SEG_FAULT",
                        proceso->pid);

                t_paquete* paquete_fin = crear_paquete(SYSCALL_EXIT);
                agregar_a_paquete(paquete_fin, &proceso->pid, sizeof(int));
                pthread_mutex_lock(&mutex_conexion_memory);
                    enviar_paquete(paquete_fin, conexion_memory);
                pthread_mutex_unlock(&mutex_conexion_memory);
                eliminar_paquete(paquete_fin);

                desalojar_cpu(cpu);
                finalizar_proceso(proceso);
                break;
            }
            case COMPACTACION:{
                t_list* datos = recibir_paquete(cpu->socket_cpu);                
                int* pid = list_get(datos,0);
                int pid_que_llega = *pid;

                if (proceso == NULL || proceso->pid != pid_que_llega || proceso->estado != RUNNING) {                    
                    list_destroy_and_destroy_elements(datos, free);
                    sem_post(&respuesta_compactacion_cpu);
                    break;
                }

                log_info(scheduler_logger, "## (%d) - Desalojado por compactacion", *pid);
                list_destroy_and_destroy_elements(datos, free);
                desalojar_cpu(cpu);

                // Excepcionalmente, los desalojados por compactación van al principio de READY.
                desalojar_a_ready_frente(proceso);

                sem_post(&sem_hay_proceso_en_ready);
                sem_post(&respuesta_compactacion_cpu);

                break;
            }
            case FIN_QUANTUM: { //la CPU nos responde diciendo mira este es mi proceso corriendo (nos pasa el pid)
                t_list* datos = recibir_paquete(cpu->socket_cpu);                
                int* pid = list_get(datos,0);
                int pid_que_llega = *pid;

                if (proceso == NULL || proceso->pid != pid_que_llega || proceso->estado != RUNNING) {
                    log_warning(scheduler_logger, "FIN_QUANTUM ignorado. El proceso ya se bloqueó o terminó.");
                    list_destroy_and_destroy_elements(datos, free);
                    break;
                }

                log_info(scheduler_logger, "## (%d) - Desalojado por fin de quantum", *pid);
                list_destroy_and_destroy_elements(datos, free);
                desalojar_cpu(cpu);

                cambiar_estado(proceso, READY);

                sem_post(&sem_hay_proceso_en_ready);
                break;
            }

            case DESALOJO_PRIORIDAD: {
                t_list* datos = recibir_paquete(cpu->socket_cpu);
                int* pid = list_get(datos, 0);
                int pid_que_llega = *pid;
                list_destroy_and_destroy_elements(datos, free);

                if (proceso == NULL || proceso->pid != pid_que_llega || proceso->estado != RUNNING) {
                    log_warning(scheduler_logger, "DESALOJO_PRIORIDAD ignorada. El proceso ya no está en RUNNING.");
                    break;
                    }

                log_info(scheduler_logger,
                "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d",
                proceso->pid, proceso->prioridad_actual, cpu->pid_desalojante, cpu->prioridad_desalojante);

                desalojar_cpu(cpu);
                cambiar_estado(proceso, READY);

                sem_post(&sem_hay_proceso_en_ready);
                break;
            }

            default:
                log_warning(scheduler_logger, "Operación desconocida recibida de CPU: %d", cod_op);
                break;
        }
    }

    return NULL;
}

void desalojar_cpu(t_cpu* cpu){
    pthread_mutex_lock(&mutex_cpus);
        cpu->estado_ocupacion = 0;
        cpu->pid_ejecutandose = -1;
        sem_post(&sem_cpu_libre);
    pthread_mutex_unlock(&mutex_cpus);
}

void mandar_id_segmento_memory(int id, int pid){
    t_paquete* paquete_a_enviar = crear_paquete(ELIMINAR_SEGMENTO);
    agregar_a_paquete(paquete_a_enviar, &id, sizeof(int));
    agregar_a_paquete(paquete_a_enviar,&pid,sizeof(int));
    enviar_paquete(paquete_a_enviar, conexion_memory);

    eliminar_paquete(paquete_a_enviar);
}

void mandar_info_segmento_memory(int tamanio, int id, int pid){
    t_paquete* paquete_a_enviar = crear_paquete(CREAR_SEGMENTO);
    agregar_a_paquete(paquete_a_enviar, &id, sizeof(int));
    agregar_a_paquete(paquete_a_enviar, &tamanio, sizeof(int));
    agregar_a_paquete(paquete_a_enviar,&pid,sizeof(int));
    enviar_paquete(paquete_a_enviar, conexion_memory);

    eliminar_paquete(paquete_a_enviar);
}

void manejar_compactacion(t_cpu* cpu){
    sem_wait(&sem_gate_planificador); //bloqueo el planificador de cp
    //se necesita compactacion

    suspender_todos_los_procesos(cpu);
    log_info(scheduler_logger,"suspendi todos los procesos");
    
    t_paquete* solicitud_compactacion =crear_paquete(SOLICITAR_COMPACTACION);
    int ok = 1; 
    agregar_a_paquete(solicitud_compactacion, &ok, sizeof(int));
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_paquete(solicitud_compactacion,conexion_memory);
    pthread_mutex_unlock(&mutex_conexion_memory);
    sem_wait(&sem_compactacion);
    sem_post(&sem_gate_planificador);
}

void suspender_todos_los_procesos(t_cpu* cpu_solicitante){
    int socket_solicitante = cpu_solicitante ? cpu_solicitante->socket_cpu : -1;

    bool cpus_ocupadas(void* cpu){
		t_cpu* cpu_ocupada = (t_cpu*) cpu;
		return cpu_ocupada->estado_ocupacion == 1 && cpu_ocupada->socket_cpu != socket_solicitante;
	}
    int interrupcion= COMPACTACION;
    pthread_mutex_lock(&mutex_cpus);
        t_list* lista_ocupados=list_filter(lista_cpus,cpus_ocupadas);
    pthread_mutex_unlock(&mutex_cpus);

    for(int i=0; i<list_size(lista_ocupados);i++){
        t_cpu* cpu=list_get(lista_ocupados,i);
        send(cpu->socket_cpu, &interrupcion, sizeof(int), 0);
        
    }

    for(int i=0; i<list_size(lista_ocupados); i++){
        sem_wait(&respuesta_compactacion_cpu);
    }
    list_destroy(lista_ocupados);
}

void mandar_confirmacion_a_cpu(t_cpu* cpu, int ok){
    t_paquete* paquete=crear_paquete(SYSCALL_MEM_ALLOC);
    agregar_a_paquete(paquete, &ok, sizeof(int));

    enviar_paquete(paquete, cpu->socket_cpu);
    eliminar_paquete(paquete);
}

void finalizar_proceso_por_oom(t_cpu* cpu, t_pcb* proceso){
    // 1. Avisar a la CPU que su proceso se finaliza (ok = 0) ANTES de liberar la CPU,
    //    para que la respuesta viaje antes de que el despachador pueda mandarle otro proceso.
    mandar_confirmacion_a_cpu(cpu, 0);

    // 2. Notificar a Memoria para liberar el proceso (igual que EXIT).
    t_paquete* paquete_fin = crear_paquete(SYSCALL_EXIT);
    agregar_a_paquete(paquete_fin, &proceso->pid, sizeof(int));
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_paquete(paquete_fin, conexion_memory);
    pthread_mutex_unlock(&mutex_conexion_memory);
    eliminar_paquete(paquete_fin);

    // 3. Liberar la CPU y finalizar el proceso en el scheduler.
    desalojar_cpu(cpu);
    finalizar_proceso(proceso);
}