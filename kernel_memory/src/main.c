#include <utils/hello.h>
#include <utils/conexion.h>

// t_log* logger;

int main(void) {

    t_log* logger;
	t_config* config;
    int conexion;
    char* puerto_escucha;

    logger = iniciar_logger("kernel_memory.log","LOGGER_KERNEL_MEMORY");
    config= config_create("kernel_memory.config");

    //Servidor (abrir conexiones para los clientes Scheduler,Memory Stick,Swap y CPU )
    
    puerto_escucha= config_get_string_value(config,"PUERTO_ESCUCHA");
    int server_kernel_memory = iniciar_servidor(logger,puerto_escucha,"Kernel conectado");

	log_info(logger, "Servidor listo para recibir a los clientes");
	

t_list* lista;

	while (1) {
		int cliente = esperar_cliente(server_kernel_memory,logger,"Se conecto un cliente");

		int cod_op = recibir_operacion(cliente);
		switch (cod_op) {
		case MENSAJE:
			recibir_mensaje(cliente,logger);
			break;
		case PAQUETE:
			lista = recibir_paquete(cliente);
			log_info(logger, "Me llegaron los siguientes valores:\n");
			list_iterate(lista, (void*) iterator);
			break;
		case -1:
			log_error(logger, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			log_warning(logger,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}
	return EXIT_SUCCESS;
    //Se tiene que poder diferenciar luego de la entrada de donde viene el cliente 

    //log_info(logger, "Servidor listo para recibir al cliente (cpu)");
    //int cliente_cpu = esperar_cliente(server_kernel_memory,logger);
    
	
}










