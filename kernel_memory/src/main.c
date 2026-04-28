#include "inicializador.h"

int main(int argc, char* argv[]) {
	
	if(argc < 2){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
	archivo_config = strdup(argv[1]);
	
	inicalizar_logs();
	incializar_config();
    
	//Iniciar Conexion de servidor
	server_kernel_memory = iniciar_servidor(memory_logger,PUERTO_ESCUCHA,"Kernel conectado");
	log_info(memory_logger, "Servidor listo para recibir a los clientes");


	//recv(server_kernel_memory,quien,  sizeof(t_modulo), 0);


	pthread_t hilo_clientes;
	pthread_create(&hilo_clientes,NULL,atender_cliente,socket_cliente_ptr);
	pthread_detach(hilo_clientes);

	//return EXIT_SUCCESS;    
	
}

void *atender_cliente(void* socket){
	
	while (1) {
		
		int cod_op_handshake;

		int* socket_cliente = malloc(sizeof(int));
		*socket_cliente = esperar_cliente(server_kernel_memory,memory_logger,"Se conecto un cliente");

		cod_op_handshake = recibir_operacion(socket_cliente);
		//printf("%d",cod_op_handshake);

		switch (cod_op_handshake) {

		case CPU:
			log_info(memory_logger,"## CPU <ID CPU> Conectada");
			
			pthread_t hilo_cpu;
			pthread_create(&hilo_cpu,NULL,atender_cpu,socket_cliente);
			pthread_detach(hilo_cpu);

			break;
		case MEMORY_STICK:
			log_info(memory_logger,"## Memory Stick de <TAMANIO> bytes Conectada");
			break;
		case SWAP:
			log_info(memory_logger,"Se conecto una SWAP");
			break;
		case KERNEL_SCHEDULER:
			log_info(memory_logger,"## Se conecto Kernel Scheduler - FD del socket:<FD_DEL_SOCKET>");
			
			pthread_t hilo_scheduler;
			pthread_create(&hilo_scheduler,atender_scheduler,socket_cliente);
			pthread_detach(hilo_scheduler);

			break;
		case -1:
			log_error(memory_logger, "No existe Handshake");
			return EXIT_FAILURE;
		default:
			log_warning(memory_logger,"Handshake Desconocido");
			liberar_conexion(socket_cliente);
			break;
		}
	}

	/*
	t_list* lista;
		while (1) {

		int cod_op = recibir_operacion(socket_cliente);
		switch (cod_op) {
		case MENSAJE:
			recibir_mensaje(socket_cliente,memory_logger);
			break;
		case PAQUETE:
			lista = recibir_paquete(socket_cliente);
			log_info(memory_logger, "Me llegaron los siguientes valores:\n");
			list_iterate(lista, (void*) iterator);
			break;
		case -1:
			log_error(memory_logger, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			log_warning(memory_logger,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}*/

	return EXIT_SUCCESS;

}

void* atender_cpu(void* socket){
	int socket_cliente = *(int *) socket;

	free(socket);

	int cod_op;

	while(1){
		case OBTENER_INSTRUCCION:
			break;
		case OBTENER_CONTEXTO:
			break;
		case GUARDAR_CONTEXTO:
			break;

		default:
			log_warning(memory_logger, "Operacion desconocida para CPU");
			break;
	}

	//log_warning(memory_logger, "CPU desconectada");
	//liberar_conexion(socket_cliente); 

}

void* atender_scheduler(void* socket){
	int socket_cliente = *(int *) socket;

	free(socket);

	int cod_op;

	while(1){
		case CREAR_PROCESO:
			break;
		case CREAR_SEGMENTO:
			break;
		case ELIMINAR_SEGMENTO:
			break;

		default:
			log_warning(memory_logger, "Operacion desconocida para CPU");
			break;
	}

	//log_warning(memory_logger, "CPU desconectada");
	//liberar_conexion(socket_cliente); 

}









