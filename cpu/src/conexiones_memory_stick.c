#include "conexiones_memory_stick.h"

void conectar_con_memory_sticks_existentes(int socket_memory){
    t_paquete* solicitud_conexion= crear_paquete(CONEXION_MS);
    enviar_paquete(solicitud_conexion,socket_memory);
    eliminar_paquete(solicitud_conexion);
}

int recibir_operacion_km(int socket_km) {
    while (1) {
        int cod_op = recibir_operacion(socket_km);
        
        if (cod_op == CONEXION_MS) {
            // Llegó un MS intruso, lo atajamos y guardamos
            t_memory_stick* stick = recibir_info_memory_stick(socket_km);
            
            int socket_stick = crear_conexion(stick->ip, stick->puerto, CPU);
            stick->socket = socket_stick;
            
            pthread_mutex_lock(&mutex_lista_ms);
                list_add(lista_memory_sticks, stick);
            pthread_mutex_unlock(&mutex_lista_ms);
            
            log_info(logger_cpu, "Se conectó un nuevo Memory Stick: %d en puerto %s", stick->id, stick->puerto);
        } 
        else if (cod_op == -1) {
            log_error(logger_cpu, "Kernel Memory se desconectó.");
            exit(EXIT_FAILURE);
        }
        else {
            // Era el paquete que el hilo principal estaba esperando (CONTEXTO, INSTRUCCION, etc)
            return cod_op;
        }
    }
}