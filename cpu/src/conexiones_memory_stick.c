#include "conexiones_memory_stick.h"

void conectar_con_memory_sticks_existentes(int socket_memory){
    t_paquete* solicitud_conexion= crear_paquete(CONEXION_MS);
    enviar_paquete(solicitud_conexion,socket_memory);
    eliminar_paquete(solicitud_conexion);
}

void* atender_pedidos_km(void* arg){
    int socket_km = *(int*) arg;
    
    while(1) {
        int cod_op = recibir_operacion(socket_km);
        
        switch (cod_op) {
            
			case CONEXION_MS:{
				t_memory_stick* stick = recibir_info_memory_stick(socket_km);
                int socket_stick= crear_conexion(stick->ip, stick->puerto, CPU);
                stick->socket = socket_stick;
                pthread_mutex_lock(&mutex_lista_ms);
                    list_add(lista_memory_sticks, stick);
                pthread_mutex_unlock(&mutex_lista_ms);
                
                break;
			}
            case -1:
                log_error(logger_cpu, "Kernel Memory se desconectó.");
                return NULL;
            default:
                log_warning(logger_cpu, "Operación desconocida del KM: %d", cod_op);
                break;
        }
    }
    return NULL;
}
