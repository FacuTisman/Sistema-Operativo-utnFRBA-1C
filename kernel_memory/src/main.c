#include <utils/hello.h>
#include <utils/conexionSv.h>

// t_log* logger;

int main(void) {
    t_log* logger = iniciar_logger("kernel_memory.log","LOGGER_KERNEL_MEMORY");
    t_config* config= config_create("kernel_memory.config");
    char* ip=config_get_string_value(config,"IP");
    char* puerto= config_get_string_value(config,"PUERTO");

//no se si esta bien
    int server_kernel_memory = iniciar_servidor(logger,ip,puerto);
	log_info(logger, "Servidor listo para recibir al cliente (kernel_scheduler)");
	int cliente_kernel_scheduler = esperar_cliente(server_kernel_memory,logger);
    log_info(logger, "Servidor listo para recibir al cliente (cpu)");
    int cliente_cpu = esperar_cliente(server_kernel_memory,logger);
	
}










