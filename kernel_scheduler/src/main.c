#include "inicial.h"
#include "planificador.h"

int main(int argc, char* argv[]) {

	if(argc < 2){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
	archivo_config = strdup(argv[1]);

// INICIAMOS LOG Y CONFIG

    scheduler_logger = log_create("kernel_scheduler.log","KERNEL_SCHEDULER_LOGGER",1,LOG_LEVEL_INFO);
    scheduler_config = config_create(archivo_config);

// PARTE CLIENTE (cliente de Kernel)

    ip_memory = config_get_string_value(scheduler_config,"IP_MEMORY");
    puerto_kernel_memory = config_get_string_value(scheduler_config,"PUERTO_MEMORY");

    conexion_memory = crear_conexion(ip_memory,puerto_kernel_memory,KERNEL_SCHEDULER);

	log_info(scheduler_logger,"## Conectado a Kernel Memory");

	inicializar_planificadores(); //crea las colas e incia los semaforos
	
	crear_proceso(argv[2],0); //PROCESO INICIAL

	//enviar_mensaje(MENSAJE,"hola soy el kernel scheduler",conexion_memory);

//  PARTE SERVIDOR 
//  Cliente CPU y IO
    
    puerto_escucha = config_get_string_value(scheduler_config,"PUERTO_ESCUCHA");
    
    server_kernel_scheduler= iniciar_servidor(scheduler_logger,puerto_escucha,"Scheduler conectado");

    // Servidor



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

//HANDSHAKE (UNICA VEZ)

		switch (cod_op_handshake) {

		case CPU:
			int id_cpu = recibir_id(socket_cliente);
			log_info(scheduler_logger,"## CPU %d Conectada", id_cpu);
			list_add(lista_cpus,id_cpu);
			break;
		case IO:
			log_info(scheduler_logger,"## IO conectada");
			break;
		case -1:
			log_error(scheduler_logger, "No existe Handshake");
			return NULL ;
		default:
			log_warning(scheduler_logger,"Handshake Desconocido");
			liberar_conexion(socket_cliente);
			break;
		}
	
	return EXIT_SUCCESS;

}



