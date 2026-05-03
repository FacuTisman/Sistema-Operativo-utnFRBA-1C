#include "inicial.h"


int main(int argc, char* argv[]) {

    

    int conexion;
    char* ip_memory;
    char* puerto_escucha;

// INICIAMOS LOG Y CONFIG

    scheduler_logger = log_create("kernel_scheduler.log","KERNEL_SCHEDULER_LOGGER",1,LOG_LEVEL_INFO);
    scheduler_config = config_create("kernel_scheduler.config");


// PARTE CLIENTE (cliente de Kernel)

    ip_memory = config_get_string_value(scheduler_config,"IP_MEMORY");
    char *puerto_kernel_memory= config_get_string_value(scheduler_config,"PUERTO_MEMORY");
    conexion = crear_conexion(ip_memory,puerto_kernel_memory,KERNEL_SCHEDULER);

	log_info(scheduler_logger,"## Conectado a Kernel Memory");

	crear_proceso(argv[2]); //funciona, no se por que

	enviar_mensaje(MENSAJE,"hola soy el kernel scheduler",conexion);

//  PARTE SERVIDOR 
//  Cliente CPU y IO
    
    puerto_escucha = config_get_string_value(scheduler_config,"PUERTO_ESCUCHA");
    
    server_kernel_scheduler= iniciar_servidor(scheduler_logger,puerto_escucha,"Scheduler conectado");

    // Servidor

	inicializar_planificador(); //crea las colas e incia los semaforos

	pthread_t hilo_largo_plazo;
	pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, NULL);
	pthread_detach(&hilo_largo_plazo);  

	while (1) {
		int socket_cliente = esperar_cliente(server_kernel_scheduler,scheduler_logger,"Se conecto un cliente");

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

	
		int cod_op_handshake = recibir_operacion(socket_cliente);
		printf("%d",cod_op_handshake);

//HANDSHAKE (UNICA VEZ)

		switch (cod_op_handshake) {

		case CPU:
			log_info(scheduler_logger,"## CPU <ID CPU> Conectada");
			break;
		case IO:
			log_info(scheduler_logger,"## IO conectada");
			break;
		case -1:
			log_error(scheduler_logger, "No existe Handshake");
			return EXIT_FAILURE;
		default:
			log_warning(scheduler_logger,"Handshake Desconocido");
			liberar_conexion(socket_cliente);
			break;
		}
	
	t_list* lista;
		while (1) {

		int cod_op = recibir_operacion(socket_cliente);
		switch (cod_op) {
		case MENSAJE:
			recibir_mensaje(socket_cliente,scheduler_logger);
			break;
		case PAQUETE:
			lista = recibir_paquete(socket_cliente);
			log_info(scheduler_logger, "Me llegaron los siguientes valores:\n");
			list_iterate(lista, (void*) iterator);
			break;
		case -1:
			log_error(scheduler_logger, "el cliente se desconecto. Terminando servidor");
			return EXIT_FAILURE;
		default:
			log_warning(scheduler_logger,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	}
	return EXIT_SUCCESS;

}



