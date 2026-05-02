#include "ciclo_instruccion.h"


int esperar_procesos_del_scheduler(int socket_scheduler){
    int pid= recibir_operacion(socket_scheduler);
    return pid;
}

t_contextoEjecucion* solicitar_contexto(int socket_memory, int pid){
    enviar_pid(int pid);
    
    t_contextoEjecucion* contexto = recibir_paquete(socket_memory);
    return contexto;
}

char* fetch(t_contextoEjecucion* contexto){

}

void decode_y_execute(t_contextoEjecucion* contexto, char* instruccion){

}

void ejecutar_ciclo_instruccion(t_contextoEjecucion* contexto, int pid){
    while(!check_interrupt(pid)){
        char* instruccion= fetch(contexto);
        decode_y_execute(contexto,instruccion);
    }
}

