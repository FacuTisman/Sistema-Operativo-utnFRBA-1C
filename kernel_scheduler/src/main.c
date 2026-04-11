#include <utils/hello.h>
#include <utils/conexionCli.h>
#include <utils/conexionSv.h>

int main(int argc, char* argv[]) {

    t_log* logger;
	t_config* config;
    int conexion;
    char* ip;
    char* puerto;

// INICIAMOS LOG Y CONFIG

    logger = log_create("kernel_scheduler.log","KERNEL_SCHEDULER_LOGGER",1,LOG_LEVEL_INFO);
    config = config_create("kernel_scheduler.config");


// PARTE CLIENTE
    


    ip=config_get_string_value(config,"IP");
    char *puerto_kernel_memory= config_get_string_value(config,"PUERTO_K_M");
    conexion = crear_conexion(ip,puerto_kernel_memory);


    
//       PARTE SERVIDOR
    puerto = config_get_string_value(config,"PUERTO");
    int server_kernel_scheduler= iniciar_servidor(logger,ip,puerto);
    log_info(logger, "Servidor listo para recibir al cliente (cpu)");
	int cliente_kernel_scheduler = esperar_cliente(server_kernel_scheduler,logger);
    return 0;

}