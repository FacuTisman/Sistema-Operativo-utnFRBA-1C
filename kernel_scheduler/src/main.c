#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {

	t_modulo codigo=KERNEL_SCHEDULER;
    t_log* logger;
	t_config* config;
    int conexion;
    char* ip_memory;
    char* puerto_escucha;

// INICIAMOS LOG Y CONFIG

    logger = log_create("kernel_scheduler.log","KERNEL_SCHEDULER_LOGGER",1,LOG_LEVEL_INFO);
    config = config_create("kernel_scheduler.config");


// PARTE CLIENTE (cliente de Kernel)

    ip_memory = config_get_string_value(config,"IP_MEMORY");
    char *puerto_kernel_memory= config_get_string_value(config,"PUERTO_MEMORY");
    conexion = crear_conexion(ip_memory,puerto_kernel_memory);

	//send(conexion,&codigo, sizeof(t_modulo), 0);

	enviar_mensaje("hola soy el kernel scheduler",conexion);
    

//  PARTE SERVIDOR 
//  Cliente CPU y IO
    
    puerto_escucha = config_get_string_value(config,"PUERTO_ESCUCHA");
    
    int server_kernel_scheduler= iniciar_servidor(logger,puerto_escucha,"Scheduler conectado");

    // Servidor

    //logger = log_create("log.log", "Servidor", 1, LOG_LEVEL_DEBUG);

	t_list* lista;

	while (1) {
		int cliente = esperar_cliente(server_kernel_scheduler,logger,"Se conecto un cliente");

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



    return 0;

}