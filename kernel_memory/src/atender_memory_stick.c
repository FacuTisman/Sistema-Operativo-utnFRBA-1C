#include "atender_memory_stick.h"
#include "atender_cpu.h"

/* Hilo lector dedicado por Memory Stick. Replica el patrón de atender_memory del
   scheduler: es el ÚNICO lector de stick->info->socket. Recibe las respuestas de
   lectura/escritura y las entrega al requester (leer_dato/escribir_dato) vía
   sem_respuesta. Detecta la desconexión del stick y avisa al scheduler (BSOD). */
void* atender_memory_stick(void* arg){
    t_stick_km* stick = (t_stick_km*) arg;

    while(1){
        int cod_op = recibir_operacion(stick->info->socket);

        switch(cod_op){
            case MEMORIA_LEIDA: {
                // guardo el paquete con los bytes leídos; el requester lo consume
                stick->respuesta = recibir_paquete(stick->info->socket);
                sem_post(&stick->sem_respuesta);

                break;
            }
            case MEMORIA_ESCRITA:{
                // sólo confirmación: drena el buffer vacío y despierta al requester
                t_list* respuesta = recibir_paquete(stick->info->socket);
                list_destroy_and_destroy_elements(respuesta, free);
                sem_post(&stick->sem_respuesta);
                break;
            }

            case -1:{
                // desconexión: la memoria queda corrupta -> BSOD al scheduler
                log_error(memory_logger, "Memory Stick %d desconectado", stick->info->id);

                stick->conectado = false;
                sem_post(&stick->sem_respuesta); // desbloquea a un requester que esté esperando

                if(socket_scheduler_global != -1){
                    t_paquete* paquete_bsod = crear_paquete(BSOD);
                    enviar_paquete(paquete_bsod, socket_scheduler_global);
                    eliminar_paquete(paquete_bsod);
                }

                pthread_mutex_lock(&mutex_lista_ms);
                    bool mismo_id(void* elemento){
                        return ((t_stick_km*)elemento)->info->id == stick->info->id;
                    }
                    list_remove_by_condition(lista_memory_stick, mismo_id);
                pthread_mutex_unlock(&mutex_lista_ms);

                free(stick->info->puerto);
                free(stick->info->ip);
                free(stick->info);
                free(stick->respuesta);
                free(stick);
                //falteria agregar mas free

                return NULL;
            }



            default:
                log_warning(memory_logger, "Operación desconocida del Memory Stick %d: %d",
                    stick->info->id, cod_op);
                break;
        }
    }

    return NULL;
}
