#include "conexiones_memory_stick.h"


t_list* lista_memory_sticks = NULL;
int id_cpu_global;

void conectar_con_memory_sticks_existentes(int socket_memory){
    t_paquete* solicitud_conexion= crear_paquete(CONEXION_MS);
    enviar_paquete(solicitud_conexion,socket_memory);
    eliminar_paquete(solicitud_conexion);
}

int recibir_operacion_km(int socket_km) {
    while (1) {
        int cod_op = recibir_operacion(socket_km);
        
        if (cod_op == CONEXION_MS) {
            t_memory_stick* stick = recibir_info_memory_stick(socket_km);

            // Retry corto: el KM notifica apenas registra al stick, que puede no haber
            // levantado todavia su servidor de escucha (tarda unos ms tras recibir el offset).
            int socket_stick = crear_conexion_con_reintentos(stick->ip, stick->puerto, CPU,
                logger_cpu, "Memory Stick", 10, 500);

            if (socket_stick == -1) {
                log_error(logger_cpu,
                    "Memory Stick %d inalcanzable en %s:%s. Se descarta (revisar IP_MEMORY_STICK de ese stick).",
                    stick->id, stick->ip, stick->puerto);
                free(stick->ip);
                free(stick->puerto);
                free(stick);
                continue;
            }

            stick->socket = socket_stick;

            pthread_mutex_lock(&mutex_lista_ms);
                list_add(lista_memory_sticks, stick);
            pthread_mutex_unlock(&mutex_lista_ms);

            enviar_id(socket_stick, id_cpu_global);

            log_info(logger_cpu, "Se conectó un nuevo Memory Stick: %d en puerto %s", stick->id, stick->puerto);
        }
        else if (cod_op == -1) {
            log_error(logger_cpu, "Kernel Memory se desconectó.");
            exit(EXIT_FAILURE);
        }
        else {
            return cod_op;
        }
    }
}