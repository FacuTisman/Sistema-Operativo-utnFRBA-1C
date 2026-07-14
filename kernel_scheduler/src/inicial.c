#include "inicial.h"
#include "planificador.h"

t_log* scheduler_logger;
t_config* scheduler_config;

int server_kernel_scheduler;
pthread_mutex_t lock_contador= PTHREAD_MUTEX_INITIALIZER;
int contador=-1;
int conexion_memory=-1;
char* ip_memory;
char* puerto_escucha;
char* archivo_config;
char* puerto_kernel_memory;
void* dato_leido_km = NULL;

sem_t sem_respuesta_km;
int respuesta_km;
sem_t sem_compactacion;
sem_t respuesta_compactacion_cpu;

void crear_proceso(char* path, int prioridad){
    t_pcb* proceso= malloc(sizeof(t_pcb));
    proceso->pid= asignar_pid();
    proceso->path_instrucciones=strdup(path); //direccion archivo pseudocodigo
    proceso->prioridad=prioridad; //la syscall INIT_PROC tiene la prio 
    proceso->socket_cpu= -1; //todavia no esta conectado
    proceso->estado=NEW;
    proceso->cantidad_bloqueos=0;
    proceso -> prioridad_actual = prioridad;

    log_info(scheduler_logger,
            "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);


//puede que haya que poner semaforo para enviar pid y path
    int respuesta;
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_pid_y_path(proceso->pid, proceso->path_instrucciones);
        sem_wait(&sem_respuesta_km);
        respuesta=respuesta_km;
    pthread_mutex_unlock(&mutex_conexion_memory);

    
    if(respuesta == 1) {
        // RECIÉN ACÁ lo encolás, porque ya sabés que existe en Memoria
        pthread_mutex_lock(&mutex_new);
        queue_push(cola_new, proceso);
        pthread_mutex_unlock(&mutex_new);
        
        sem_post(&sem_hay_proceso_en_new);
    }else { 
        free(proceso->path_instrucciones); 
        free(proceso);
    }
    
}


int asignar_pid(){
    pthread_mutex_lock(&lock_contador);
        contador++;             //region critica
    pthread_mutex_unlock(&lock_contador);

    return contador;
}

void enviar_pid_y_path(int pid, char* path_instrucciones){
    t_paquete* paquete_crear_contexto = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete_crear_contexto,&pid,sizeof(pid));
    agregar_a_paquete(paquete_crear_contexto,path_instrucciones,strlen(path_instrucciones)+1);
    enviar_paquete(paquete_crear_contexto, conexion_memory);
    eliminar_paquete(paquete_crear_contexto);
}

void inicializar_atencion_memory(int conexion_memory){
    sem_init(&sem_respuesta_km,0,0);
    sem_init(&sem_compactacion,0,0);
    sem_init(&respuesta_compactacion_cpu,0,0);
    pthread_t hilo_atender_memory;
    int* socket_ptr = malloc(sizeof(int));
    *socket_ptr = conexion_memory;

    pthread_create(&hilo_atender_memory, NULL, atender_memory, socket_ptr);
    pthread_detach(hilo_atender_memory);
}

/*En caso de que se libere memoria, se agregue un memory stick nuevo, o se compacte la misma, se recorrerán todos los Procesos suspendidos por orden de prioridad y se irán des-suspendiendo si cuentan con espacio disponible para re-crear todos sus segmentos sin disparar una compactación. En caso de contar con más de un Proceso suspendido con la misma prioridad, se evaluará primero el que lleve mayor tiempo suspendido.*/

void* atender_memory(void* socket){
    int conexion_memory = *(int*)socket; 
    free(socket);
    while(1) {
        int cod_op = recibir_operacion(conexion_memory);
        
        switch(cod_op) {
            // Respuestas a pedidos de atender_cpu
            case RESPUESTA_CREAR_SEGMENTO:
            case RESPUESTA_ELIMINAR_SEGMENTO: {
                t_list* paquete = recibir_paquete(conexion_memory);
                int* valor = list_get(paquete,0);
                int resultado = *valor;
                list_destroy_and_destroy_elements(paquete, free);
                respuesta_km = resultado;
                sem_post(&sem_respuesta_km); // despierta al atender_cpu que espera
                break;
            }

            case CREAR_PROCESO:{
                t_list* paquete = recibir_paquete(conexion_memory);
                int* valor = list_get(paquete,0);
                int resultado = *valor;
                list_destroy_and_destroy_elements(paquete, free);
                respuesta_km = resultado;
                sem_post(&sem_respuesta_km);
                break;
            }

            // Notificaciones asíncronas de KM
            case COMPACTACION_FINALIZADA:{
                t_list* basura = recibir_paquete(conexion_memory);
                list_destroy_and_destroy_elements(basura, free);
                
                sem_post(&sem_compactacion); 
                sem_post(&sem_se_aniadio_memoria); //dice despues de realizar una compactacion
                log_info(scheduler_logger,"## Fin de compactación");
                break;
            }
            case AGREGO_MEMORIA:{
                t_list* paquete = recibir_paquete(conexion_memory);
                list_destroy_and_destroy_elements(paquete, free);
                sem_post(&sem_se_aniadio_memoria); // despierta al PMP
                break;
            }
            case MEMORIA_DISPONIBLE:{
                t_list* paquete = recibir_paquete(conexion_memory);
                int* valor = list_get(paquete,0);
                int resultado = *valor;
                list_destroy_and_destroy_elements(paquete, free);
                respuesta_km = resultado;
                sem_post(&sem_respuesta_km);
                break;
            }

            case RESPUESTA_SUSPENDER:
            case RESPUESTA_DESUSPENDER:{
                t_list* paquete = recibir_paquete(conexion_memory);
                int* valor = list_get(paquete,0);
                int resultado = *valor;
                list_destroy_and_destroy_elements(paquete, free);
                respuesta_km = resultado;
                sem_post(&sem_respuesta_km);
                break;
            }

            case BSOD:{
                log_error(scheduler_logger, "BSOD: memoria corrupta");

                pthread_mutex_lock(&mutex_cpus);
                    t_list* lista_cpus_ocupadas = list_filter(lista_cpus,cpu_ocupada);

                    t_list* procesos_corriendo = list_create();
                    for(int i = 0; i < list_size(lista_cpus_ocupadas); i++){
                        t_cpu* cpu_actual = list_get(lista_cpus_ocupadas, i); 

                        t_pcb* proceso = buscar_proceso_por_pid(cpu_actual->pid_ejecutandose);
                        if(proceso != NULL){
                            list_add(procesos_corriendo,proceso); 
                        }
                                     
                    }

                    for(int i = 0; i < list_size(procesos_corriendo);i++){
                        t_pcb* proceso = list_get(procesos_corriendo, i);
                        int pid = proceso->pid;
                        log_info(scheduler_logger,"## (%d) finalizó su ejecución con motivo de BSOD", pid);
                        finalizar_proceso(proceso);
                    }

                pthread_mutex_unlock(&mutex_cpus);
                exit(EXIT_FAILURE);
                break;
            }

            case MEMORIA_ESCRITA: {
                t_list* paquete = recibir_paquete(conexion_memory); 
                list_destroy_and_destroy_elements(paquete, free);
                sem_post(&sem_respuesta_km); 
                break;
            }
            case MEMORIA_LEIDA: {
                t_list* paquete = recibir_paquete(conexion_memory);
                dato_leido_km = list_get(paquete, 0); 
                list_destroy(paquete); 
                sem_post(&sem_respuesta_km); 
                break;
            }

            
            case -1:
                log_error(scheduler_logger, "KM desconectado");
                return NULL;
            
            default:
                log_warning(scheduler_logger, "Operación desconocida recibida: %d", cod_op);
                break;
        }
    }
}