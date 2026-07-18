#include "ciclo_instruccion.h"
#include "conexiones_memory_stick.h"
extern t_log* logger_cpu;

void* atender_pedidos_km(void*);
pthread_mutex_t mutex_lista_ms = PTHREAD_MUTEX_INITIALIZER;




int main(int argc, char* argv[]) {

    if(argc < 3) {
        fprintf(stderr, "Uso: %s [ArchivoConfig] [Identificador]\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    lista_memory_sticks=list_create();
    int id_cpu = atoi(argv[2]);

    id_cpu_global=id_cpu;

    logger_cpu = log_create("cpu.log","CPU_LOGGER",1,LOG_LEVEL_INFO);

    char* archivo_config = strdup(argv[1]);

    t_config* config= config_create(archivo_config);

    //conexion 1 scheduler
    char* ip_scheduler =config_get_string_value(config,"IP_SCHEDULER");
    char* puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");    
    int conexion_scheduler=crear_conexion_con_reintentos(ip_scheduler,puerto_scheduler, CPU,
        logger_cpu, "Kernel Scheduler", 30, 1000);
    if(conexion_scheduler == -1) {
        return EXIT_FAILURE;
    }
    enviar_id(conexion_scheduler,id_cpu);
    log_info(logger_cpu,"Conectado al kernel scheduler");

    //conexion 2 kernel
    char* ip_kernel_memory = config_get_string_value(config,"IP_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config,"PUERTO_MEMORY");
    int conexion_memory=crear_conexion_con_reintentos(ip_kernel_memory,puerto_kernel_memory, CPU,
        logger_cpu, "Kernel Memory", 30, 1000);
    if(conexion_memory == -1) {
        return EXIT_FAILURE;
    }
    enviar_id(conexion_memory,id_cpu);

    recv(conexion_memory, &tamanio_segmento_max, sizeof(uint32_t), MSG_WAITALL);

    log_info(logger_cpu,"Conectado al kernel memory");

    conectar_con_memory_sticks_existentes(conexion_memory);

    //Cliente
    
    while(1){
        int pid= esperar_procesos_del_scheduler(conexion_scheduler);

        t_contextoEjecucion* contexto= solicitar_contexto(conexion_memory, pid);

        ejecutar_ciclo_instruccion(contexto,pid, conexion_memory,conexion_scheduler);

        destruir_contexto(contexto);
    }
    return 0;
}
