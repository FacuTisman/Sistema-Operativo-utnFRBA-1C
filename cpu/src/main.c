#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {

    t_log* logger;
	t_config* config;

    logger = log_create("cpu.log","CPU_LOGGER",1,LOG_LEVEL_INFO);
    
    config= config_create("cpu.config");

    //conexion 1 scheduler
    char* ip_scheduler =config_get_string_value(config,"IP_SCHEDULER");
    char* puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");    
    int conexion_scheduler=crear_conexion(ip_scheduler,puerto_scheduler, CPU);
    log_info(logger,"Conectado al kernel scheduler");
    
    //conexion 2 kernel
    char* ip_kernel_memory = config_get_string_value(config,"IP_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config,"PUERTO_MEMORY");   
    int conexion_memory=crear_conexion(ip_kernel_memory,puerto_kernel_memory, CPU);
    log_info(logger,"Conectado al kernel memory");

    //conexion 3 memory stick
    char* ip_memory_stick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memory_stick = config_get_string_value(config,"PUERTO_MEMORY_STICK");
    int conexion_memory_stick = crear_conexion(ip_memory_stick,puerto_memory_stick, CPU);
    
    log_info(logger,"Conectado al memory stick");
    
    //Cliente
    // enviar_mensaje(MENSAJE,"Hola desde CPU",conexion_scheduler)
    // enviar_mensaje(CPU,"Hola desde cpu", conexion_memory);  
    // enviar_mensaje(MENSAJE,"Hola desde CPU",conexion_memory_stick);
    while(1){
    int pid= esperar_procesos_del_scheduler(conexion_scheduler);
    t_contextoEjecucion* contexto= solicitar_contexto(conexion_memory);
    ejecutar_ciclo_instruccion(contexto, pid);
    }
    return 0;
}

