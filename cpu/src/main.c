#include "ciclo_instruccion.h"

int main(int argc, char* argv[]) {

    if(argc < 3) {
        fprintf(stderr, "Uso: %s [ArchivoConfig] [Identificador]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    
	char* archivo_config = strdup(argv[1]);
    int id_cpu = atoi(argv[2]);

    t_log* logger_cpu = log_create("cpu.log","CPU_LOGGER",1,LOG_LEVEL_INFO);
    
    t_config* config= config_create(archivo_config);

    //conexion 1 scheduler
    char* ip_scheduler =config_get_string_value(config,"IP_SCHEDULER");
    char* puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");    
    int conexion_scheduler=crear_conexion(ip_scheduler,puerto_scheduler, CPU);
    send(conexion_scheduler, &id_cpu, sizeof(int), 0);
    log_info(logger_cpu,"Conectado al kernel scheduler");
    
    //conexion 2 kernel
    char* ip_kernel_memory = config_get_string_value(config,"IP_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config,"PUERTO_MEMORY");   
    int conexion_memory=crear_conexion(ip_kernel_memory,puerto_kernel_memory, CPU);
    //send(conexion_memory, &id_cpu, sizeof(int), 0);
    log_info(logger_cpu,"Conectado al kernel memory");

    //conexion 3 memory stick
    /*
    char* ip_memory_stick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memory_stick = config_get_string_value(config,"PUERTO_MEMORY_STICK");
    int conexion_memory_stick = crear_conexion(ip_memory_stick,puerto_memory_stick, CPU);
    //send(conexion_memory_stick, &id_cpu, sizeof(int), 0);
    log_info(logger_cpu,"Conectado al memory stick");
    */

    //Cliente
    // enviar_mensaje(MENSAJE,"Hola desde CPU",conexion_scheduler)
    // enviar_mensaje(CPU,"Hola desde cpu", conexion_memory);  
    // enviar_mensaje(MENSAJE,"Hola desde CPU",conexion_memory_stick);
    
    while(1){
        log_info(logger_cpu,"espero a scheduler");
        int pid= esperar_procesos_del_scheduler(conexion_scheduler);


        t_contextoEjecucion* contexto= solicitar_contexto(conexion_memory, pid);

        ejecutar_ciclo_instruccion(contexto, conexion_memory,conexion_scheduler);
    }
    return 0;
}

