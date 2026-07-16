#ifndef KERNELMEMORY_CPU_H
#define KERNELMEMORY_CPU_H

#include "inicializador.h"

typedef struct {
    int socket_cpu;
    int id_cpu;
}t_cpu_km;

extern pthread_mutex_t mutex_lista_ms;
extern pthread_mutex_t mutex_lista_cpus;

void* atender_cpu(void* socket);
void buscar_instruccion(int socket_cliente);
void obtener_contexto(int socket_cliente);
void actualizar_contexto(int socket_cliente);
char* obtener_instruccion(char* path, int numero_linea);
t_proceso* buscar_proceso(int pid_buscado);
void conectar_cpu_con_memory_sticks(int socket_cpu);
void eliminar_cpu(int);
#endif

