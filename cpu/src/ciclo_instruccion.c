#include "ciclo_instruccion.h"


t_log* logger_cpu = NULL;

int esperar_procesos_del_scheduler(int socket_scheduler){
    int pid= recibir_operacion(socket_scheduler);
    return pid;
}

t_contextoEjecucion* solicitar_contexto(int socket_memory, int pid){
    t_paquete* enviar_pid=crear_paquete(OBTENER_CONTEXTO);
    agregar_a_paquete(enviar_pid, &pid,sizeof(int));
    enviar_paquete(enviar_pid,socket_memory);
    log_info(logger_cpu,"envie pid");
    eliminar_paquete(enviar_pid);
    recibir_operacion(socket_memory);
    t_contextoEjecucion* contexto_obtenido= recibir_contexto(socket_memory);
    log_info(logger_cpu,"encontre contexto");
    return contexto_obtenido;
}

void actualizarContexto(t_contextoEjecucion* contexto, int socket_memory){
    t_paquete* contexto_actualizado= crear_paquete(ACTUALIZAR_CONTEXTO);
    agregar_a_paquete(contexto_actualizado, contexto,sizeof(t_contextoEjecucion));
    enviar_paquete(contexto_actualizado, socket_memory);
    eliminar_paquete(contexto_actualizado);
}

int check_interrupt(int socket_sc) {
    int interrupcion;

    if(recv(socket_sc ,&interrupcion, sizeof(int), MSG_DONTWAIT) > 0) {

        return interrupcion; // llegó una interrupción real
    }
    return 0; // no había nada, no hay interrupción
}


char* fetch(t_contextoEjecucion* contexto, int socket_memory){
    t_paquete* paquete_instruccion=crear_paquete(OBTENER_INSTRUCCION);
    
    agregar_a_paquete(paquete_instruccion, &contexto->PC,sizeof(int)); 
    agregar_a_paquete(paquete_instruccion, &contexto->pid,sizeof(int));

    enviar_paquete(paquete_instruccion, socket_memory);
    eliminar_paquete(paquete_instruccion);

    recibir_operacion(socket_memory);

    t_list* valores= recibir_paquete(socket_memory);
    char* instruccion_recibida = strdup((char*) list_get(valores, 0));
    list_destroy_and_destroy_elements(valores, free);

    log_info(logger_cpu,"## PID: %d - FETCH - Program Counter: %d",contexto->pid, contexto->PC);

    return instruccion_recibida;
}

void decode_y_execute(t_contextoEjecucion* contexto, char* instruccion){

    char** partes = string_split(instruccion, " ");
    char* operacion = partes[0];

    t_instruccion_cpu tipo = obtener_tipo_instruccion(operacion);

    log_info(logger_cpu, "## PID: %d - Ejecutando %s"contexto->pid,instruccion);


    switch(tipo){

        case NOOP:
            // No hace nada. Al final se incrementa PC.
            break;

        case SET: 

            char* reg = partes[1];
            uint32_t valor = atoi(partes[2]);

            asignar_registro(contexto,valor);
            
            break;
        
        case SUM: 

            break;

        case SUB:
            break;

        case JNZ:
            break;

        case COPY_MEM:
            break;

        case MOV_IN:
            break;

        case MOV_OUT:
            break;
        

        //
        case MUTEX_CREATE:
            break;

        case MUTEX_LOCK:
            break;

        case MUTE_UNLOCK:
            break;

        case MEM_ALLOC:
            break;

        case MEM_ALLOC:
            break;

        case SLEEP:
            break;

        case STDOUT:
            break;
        case STDIN:
            break;
        case INIT_PROC:
            break;
        case EXIT:
            break;
}

void ejecutar_ciclo_instruccion(t_contextoEjecucion* contexto, int socket_memory, int socket_scheduler){
    while(1) {
        char* instruccion = fetch(contexto, socket_memory);
        decode_y_execute(contexto, instruccion);

        contexto->PC++;
        
        // Check interrupt AL FINAL de cada ciclo
        int interrupcion = check_interrupt(socket_scheduler);
        if(interrupcion > 0) {
            log_warning(logger_cpu, "## Interrupción recibida");
            
            break;
            }
    }

    actualizarContexto(contexto, socket_memory);
    // devolver PID al scheduler con motivo
    
    enviar_a_scheduler(contexto->pid);
    //interrupcion VEN PARA ACA
}

/*
t_instruccion_cpu obtener_tipo_instruccion(char* operacion) {
    if (strcmp(operacion, "NOOP") == 0) return NOOP;

    if (strcmp(operacion, "SET") == 0) return SET;
    if (strcmp(operacion, "SUM") == 0) return SUM;
    if (strcmp(operacion, "SUB") == 0) return SUB;
    if (strcmp(operacion, "JNZ") == 0) return JNZ;

    if (strcmp(operacion, "MOV_IN") == 0) return MOV_IN;
    if (strcmp(operacion, "MOV_OUT") == 0) return MOV_OUT;
    if (strcmp(operacion, "COPY_MEM") == 0) return COPY_MEM;

    if (strcmp(operacion, "MUTEX_CREATE") == 0) return MUTEX_CREATE;
    if (strcmp(operacion, "MUTEX_LOCK") == 0) return MUTEX_LOCK;
    if (strcmp(operacion, "MUTEX_UNLOCK") == 0) return MUTEX_UNLOCK;

    if (strcmp(operacion, "MEM_ALLOC") == 0) return MEM_ALLOC;
    if (strcmp(operacion, "MEM_FREE") == 0) return MEM_FREE;

    if (strcmp(operacion, "SLEEP") == 0) return SLEEP;
    if (strcmp(operacion, "STDIN") == 0) return STDIN;
    if (strcmp(operacion, "STDOUT") == 0) return STDOUT;

    if (strcmp(operacion, "INIT_PROC") == 0) return INIT_PROC;
    if (strcmp(operacion, "EXIT") == 0) return EXIT;

    return DESCONOCIDA;
}

uint32_t obtener_registro(t_contextoEjecucion* contexto, const char* registro){

    if(strcmp(registro, "AX") == 0) return contexto->registro.AX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.BX;
    if(strcmp(registro, "CX") == 0 ) return contexto->registro.CX; 
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.DX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.EAX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.EBX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.ECX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.EDX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.SI;
    if(strcmp(registro, "BX") == 0 ) return contexto->registro.DI;
    if(strcmp(registro, "BX") == 0 ) return contexto->PC;
    return 0;

}

void asignar_registro(t_contextoEjecucion* contexto, const char* registro, uint32_t valor){

    if(strcmp(registro. "AX") == 0 ) { contexto->registro.AX = (uint8_t)valor; }
    //...

}
*/
