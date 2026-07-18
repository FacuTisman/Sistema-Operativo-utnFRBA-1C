#include "inicializador.h"

//variable globales
t_config* memory_config;
t_log* memory_logger;
char* archivo_config;
char* PUERTO_ESCUCHA;
char* LOG_LEVEL;
int server_kernel_memory;
int socket_scheduler_global = -1;
char* SCRIPTS_BASEPATH;
int contador_ms;

pthread_mutex_t mutex_procesos= PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_ms= PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lista_cpus=PTHREAD_MUTEX_INITIALIZER;

t_list* lista_memory_stick=NULL;
t_list* lista_huecos_libres=NULL;
t_list* lista_cpus=NULL;
t_list* lista_procesos=NULL;

int SEGMENT_MAX_SIZE;
char* ALLOCATION_STRATEGY;
int COMPACTION_DELAY;
int INSTRUCTION_DELAY;


void incializar_logs(){

    memory_logger = log_create("kernel_memory.log","LOGGER_KERNEL_MEMORY",true,LOG_LEVEL_INFO);  
    
}

void incializar_config(){

    memory_config= config_create(archivo_config);

    PUERTO_ESCUCHA = config_get_string_value(memory_config,"PUERTO_ESCUCHA");
    SCRIPTS_BASEPATH = config_get_string_value(memory_config,"SCRIPTS_BASEPATH");
    SEGMENT_MAX_SIZE = config_get_int_value(memory_config, "SEGMENT_MAX_SIZE");
    ALLOCATION_STRATEGY = config_get_string_value(memory_config,"ALLOCATION_STRATEGY");
    INSTRUCTION_DELAY = config_get_int_value(memory_config,"INSTRUCTION_DELAY");
    COMPACTION_DELAY = config_get_int_value(memory_config,"COMPACTION_DELAY");
    
}