#include "ciclo_instruccion.h"
#include "conexiones_memory_stick.h"
extern t_log* logger_cpu;

void* atender_pedidos_km(void*);
pthread_mutex_t mutex_lista_ms = PTHREAD_MUTEX_INITIALIZER


int main(int argc, char* argv[]) {

    if(argc < 3) {
        fprintf(stderr, "Uso: %s [ArchivoConfig] [Identificador]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    lista_memory_sticks=list_create();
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

    //con este hilo recibe los sticks que debe conectarse
    
    pthread_t hilo_atender_km;
    pthread_create(&hilo_atender_km, NULL, atender_pedidos_km, &conexion_memory);
    pthread_detach(hilo_atender_km);

    


    //conexion 3 memory stick
    
    char* ip_memory_stick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memory_stick = config_get_string_value(config,"PUERTO_MEMORY_STICK");
    int conexion_memory_stick = crear_conexion(ip_memory_stick,puerto_memory_stick, CPU);
    enviar_id(conexion_memory_stick,id_cpu);
    log_info(logger_cpu,"Conectado al memory stick");
    

    //Cliente
    
    while(1){
        int pid= esperar_procesos_del_scheduler(conexion_scheduler);

        t_contextoEjecucion* contexto= solicitar_contexto(conexion_memory, pid);
 
        ejecutar_ciclo_instruccion(contexto,pid, conexion_memory,conexion_scheduler);
    }
    return 0;
}
