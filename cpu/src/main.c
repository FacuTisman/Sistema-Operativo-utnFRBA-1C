#include "ciclo_instruccion.h"

extern t_log* logger_cpu;

int main(int argc, char* argv[]) {

    if(argc < 3) {
        fprintf(stderr, "Uso: %s [ArchivoConfig] [Identificador]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    
	char* archivo_config = strdup(argv[1]);
    int id_cpu = atoi(argv[2]);

    logger_cpu = log_create("cpu.log","CPU_LOGGER",1,LOG_LEVEL_INFO);
    
    t_config* config= config_create(archivo_config);

    //conexion 1 scheduler
    char* ip_scheduler =config_get_string_value(config,"IP_SCHEDULER");
    char* puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");    
    int conexion_scheduler=crear_conexion(ip_scheduler,puerto_scheduler, CPU);
    enviar_id(conexion_scheduler,id_cpu);
    log_info(logger_cpu,"Conectado al kernel scheduler");
    
    //conexion 2 kernel
    char* ip_kernel_memory = config_get_string_value(config,"IP_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config,"PUERTO_MEMORY");   
    int conexion_memory=crear_conexion(ip_kernel_memory,puerto_kernel_memory, CPU);
    enviar_id(conexion_memory,id_cpu);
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
    
    while(1){
        int pid= esperar_procesos_del_scheduler(conexion_scheduler);

        log_info(logger_cpu,"me dieron el pid del proceso");
        t_contextoEjecucion* contexto= solicitar_contexto(conexion_memory, pid);
        log_info(logger_cpu,"recibi el contexto");
        ejecutar_ciclo_instruccion(contexto, conexion_memory,conexion_scheduler);
    }
    return 0;
}

