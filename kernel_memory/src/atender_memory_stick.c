#include "atender_memory_stick.h"
#include "atender_cpu.h"


void* atender_memory_stick(void* arg){
    t_memory_stick* stick = (t_memory_stick*) arg;

    while(1){
        int cop_op=recibir_operacion(stick->socket);
        //detecto la desconexion
        if(cop_op==-1){
            log_error(memory_logger, "Memory Stick %d desconectado", stick->id);
            
            if(socket_scheduler_global !=-1){
               t_paquete* paquete_bsod = crear_paquete(BSOD);
               enviar_paquete(paquete_bsod,socket_scheduler_global);
               eliminar_paquete(paquete_bsod);
            }

            pthread_mutex_lock(&mutex_lista_ms);
            bool mismo_id(void* elemento){
                return((t_memory_stick*)elemento)->id==stick->id;
            }
            
            list_remove_by_condition(lista_memory_stick, mismo_id);
            pthread_mutex_unlock(&mutex_lista_ms);
            break;
        }

    }
    
    return NULL;
}