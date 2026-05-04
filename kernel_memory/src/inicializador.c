#include "inicializador.h"

//variable globales
t_config* memory_config;
t_log* memory_logger;
char* archivo_config;
char* PUERTO_ESCUCHA;
char* LOG_LEVEL;
int server_kernel_memory;
char* SCRIPTS_BASEPATH;
t_list* lista_procesos;
pthread_mutex_t  mutex_procesos;


void incializar_logs(){

    memory_logger = log_create("kernel_memory.log","LOGGER_KERNEL_MEMORY",true,LOG_LEVEL_INFO);  
      
}

void incializar_config(){

    memory_config= config_create(archivo_config);

    PUERTO_ESCUCHA = config_get_string_value(memory_config,"PUERTO_ESCUCHA");
    SCRIPTS_BASEPATH = config_get_string_value(memory_config,"SCRIPTS_BASEPATH");


}