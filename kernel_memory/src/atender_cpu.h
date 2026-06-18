#ifndef KERNELMEMORY_CPU_H
#define KERNELMEMORY_CPU_H

#include "inicializador.h"

void* atender_cpu(void* socket);
void buscar_instruccion(int socket_cliente);
void obtener_contexto(int socket_cliente);
void actualizar_contexto(int socket_cliente);
char* obtener_instruccion(char* path, int numero_linea);
t_proceso* buscar_proceso(int pid_buscado);

#endif

