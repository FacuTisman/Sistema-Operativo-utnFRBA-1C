#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {

    t_log* logger;
	t_config* config;

    logger = log_create("memory_stick.log","MEMORY_STICK_LOGGER",1,LOG_LEVEL_INFO);
    config= config_create("memory_stick.config");

    //Cliente
    char* ip_memory = config_get_string_value(config,"IP_MEMORY");
    char *puerto_kernel_memory= config_get_string_value(config,"PUERTO_MEMORY");
    int conexion = crear_conexion(ip_memory,puerto_kernel_memory,MEMORY_STICK);

    log_info(logger,"Conectado al kernel memory");
    
    enviar_mensaje(MENSAJE,"Hola desde stick", conexion);

    //Servidor
    char* puerto_escucha= config_get_string_value(config,"PUERTO_ESCUCHA");


    int server_memory_stick = iniciar_servidor(logger,puerto_escucha,"Memory stick conectado");
	log_info(logger, "Servidor listo para recibir al cliente (Cpu)");

    t_list* lista;

	while (1) {
		int cliente = esperar_cliente(server_memory_stick,logger,"Se conecto un cliente");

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


}

