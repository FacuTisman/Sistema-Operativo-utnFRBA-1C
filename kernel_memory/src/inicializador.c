#include "inicializador.h"

//variable globales
t_config* memory_config;
t_log* memory_logger;
t_modulo *quien;
char* archivo_config;
char* PUERTO_ESCUCHA;
char* LOG_LEVEL;
int server_kernel_memory;

void incializar_logs(){

    memory_logger = log_create("kernel_memory.log","LOGGER_KERNEL_MEMORY",true,LOG_LEVEL_INFO);    
}

void incializar_config(){

    PUERTO_ESCUCHA = config_get_string_value(memory_config,"PUERTO_ESCUCHA");
}