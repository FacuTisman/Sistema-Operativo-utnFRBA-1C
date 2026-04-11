#include <utils/hello.h>
#include <utils/conexionSv.h>

// t_log* logger;

int main(void) {

    t_log* logger;
	t_config* config;
    int conexion;
    char* puerto_escucha;

    logger = iniciar_logger("kernel_memory.log","LOGGER_KERNEL_MEMORY");
    config= config_create("kernel_memory.config");
    puerto_escucha= config_get_string_value(config,"PUERTO_ESCUCHA");


//no se si esta bien

    //Servidor (abrir conexiones para los clientes Scheduler,Memory Stick,Swap y CPU )

    int server_kernel_memory = iniciar_servidor(logger,puerto_escucha,"Kernel conectado");

	log_info(logger, "Servidor listo para recibir al cliente (kernel_scheduler)");
	
    int cliente = esperar_cliente(server_kernel_memory,logger,"Se conecto el cliente");
    //Se tiene que poder diferenciar luego de la entrada de donde viene el cliente 
    
    //log_info(logger, "Servidor listo para recibir al cliente (cpu)");
    //int cliente_cpu = esperar_cliente(server_kernel_memory,logger);
	
}










