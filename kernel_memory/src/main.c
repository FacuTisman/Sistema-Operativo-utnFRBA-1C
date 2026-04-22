#include "inicializador.h"


// t_log* logger;

int main(int argc, char* argv[]) {

    int conexion;
	
	if(argc < 1){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
	archivo_config = strdup(argv[1]);
	//archivo_config = "kernel_memory.config";
	
	//inicalizar_logs();
	//incializar_config();

	memory_config = config_create(archivo_config);
	memory_logger = log_create("kernel_memory.log","LOGGER_KERNEL_MEMORY",true,LOG_LEVEL_INFO);    
	PUERTO_ESCUCHA = config_get_string_value(memory_config,"PUERTO_ESCUCHA");
    
	//Iniciar Conexion de servidor
	server_kernel_memory = iniciar_servidor(memory_logger,PUERTO_ESCUCHA,"Kernel conectado");
	log_info(memory_logger, "Servidor listo para recibir a los clientes");
	
	
	t_list* lista;
	//recv(server_kernel_memory,quien,  sizeof(t_modulo), 0);

	while (1) {
		int cliente = esperar_cliente(server_kernel_memory,memory_logger,"Se conecto un cliente");

		int cod_op = recibir_operacion(cliente);
		switch (cod_op) {
		case MENSAJE:
			recibir_mensaje(cliente,memory_logger);
			break;
		case -1:
			log_error(memory_logger, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			log_warning(memory_logger,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}
	return EXIT_SUCCESS;    
	
}










