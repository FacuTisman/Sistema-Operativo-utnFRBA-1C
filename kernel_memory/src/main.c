#include "inicializador.h"


// t_log* logger;

int main(int argc, char* argv[]) {

    int conexion;
	
	if(argc < 2){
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
		int socket_cliente = esperar_cliente(server_kernel_memory,memory_logger,"Se conecto un cliente");

		int* socket_cliente_ptr = malloc(sizeof(int));
		*socket_cliente_ptr = socket_cliente;

		pthread_t hilo;
		pthread_create(&hilo,NULL,atender_cliente,socket_cliente_ptr);
		pthread_detach(hilo);

	}
	return EXIT_SUCCESS;    
	
}

void *atender_cliente(void* socket){
	int socket_cliente = *(int*) socket;

	free(socket);

	while(1){
		int cod_op = recibir_operacion(socket_cliente);
		printf("%d",cod_op);

		switch (cod_op) {
		case MENSAJE:
			recibir_mensaje(socket_cliente,memory_logger);
			break;
		case CPU:
			log_info(memory_logger,"Se conecto una CPU");
			break;
		case MEMORY_STICK:
			log_info(memory_logger,"Se conecto Memory Stick");
			break;
		case SWAP:
			log_info(memory_logger,"Se conecto una SWAP");
			break;
		case KERNEL_SCHEDULER:
			log_info(memory_logger,"Se conecto Kernel Scheduler");
			break;
		case -1:
			log_error(memory_logger, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			log_warning(memory_logger,"Operacion desconocida. No quieras meter la pata");
			liberar_conexion(socket_cliente);
			break;
		}
	}

}








