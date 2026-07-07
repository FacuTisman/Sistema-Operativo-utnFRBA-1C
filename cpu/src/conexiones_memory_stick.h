#ifndef CPU_H_
#define CPU_H_

#include <utils/hello.h>
#include <utils/conexion.h>

extern t_log* logger_cpu;
extern int id_cpu_global;
extern t_list* lista_memory_sticks;
extern pthread_mutex_t mutex_lista_ms;
int recibir_operacion_km(int socket_km);
void conectar_con_memory_sticks_existentes();
#endif