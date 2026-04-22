#ifndef KERNEL_MEMORY_H_
#define KERNEL_MEMORY_H_

#include <utils/hello.h>
#include <utils/conexion.h>

//variable globales
extern t_config* memory_config;
extern t_log* memory_logger;
extern t_modulo *quien;
extern char* archivo_config;
extern char* PUERTO_ESCUCHA;
extern char* LOG_LEVEL;

//socket
extern int server_kernel_memory;


void inicalizar_logs();
void incializar_config();

#endif