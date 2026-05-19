#include "inicializador.h"

int main(int argc, char* argv[]) {
	
	if(argc < 2){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
	archivo_config = strdup(argv[1]);
	
	incializar_logs();
	incializar_config();
    lista_procesos=list_create(); //???

	//Iniciar Conexion de servidor
	server_kernel_memory = iniciar_servidor(memory_logger,PUERTO_ESCUCHA,"Kernel conectado");
	log_info(memory_logger, "Servidor listo para recibir a los clientes");


	//recv(server_kernel_memory,quien,  sizeof(t_modulo), 0);

	pthread_t hilo_clientes;
	pthread_create(&hilo_clientes,NULL,atender_cliente,NULL);
	pthread_join(hilo_clientes, NULL);
	//pthread_detach(hilo_clientes);

	//return EXIT_SUCCESS;    
	printf("Esto aca ");

}

void *atender_cliente(void* socket){
	
	while (1) {
		
		int cod_op_handshake;

		int* socket_cliente = malloc(sizeof(int));
		*socket_cliente = esperar_cliente(server_kernel_memory,memory_logger,"Se conecto un cliente");

		cod_op_handshake = recibir_operacion(*socket_cliente);
		//printf("%d",cod_op_handshake);

		switch (cod_op_handshake) {

		case CPU:
			int id_cpu = recibir_id(socket_cliente);
			log_info(memory_logger,"## CPU %d Conectada", id_cpu);
		
			pthread_t hilo_cpu;
			pthread_create(&hilo_cpu,NULL,atender_cpu,socket_cliente);
			pthread_detach(hilo_cpu);

			break;
		case MEMORY_STICK:
			int tamanio;
            recv(socket_cliente, &tamanio, sizeof(int), 0);
			log_info(memory_logger,"## Memory Stick de <TAMANIO> bytes Conectada");
			break;
		case SWAP:
			log_info(memory_logger,"Se conecto una SWAP");
			break;
		case KERNEL_SCHEDULER:

			log_info(memory_logger,"## Se conecto Kernel Scheduler - FD del socket:%d", *socket_cliente );
			
			pthread_t hilo_scheduler;
			pthread_create(&hilo_scheduler,NULL,atender_scheduler,socket_cliente);
			pthread_detach(hilo_scheduler);

			break;
		case -1:
			log_error(memory_logger, "No existe Handshake");
			return NULL;
		default:
			log_warning(memory_logger,"Handshake Desconocido");
			liberar_conexion(*socket_cliente);
			break;
		}
	}

}

void* atender_cpu(void* socket){
	int socket_cliente = *(int *)socket;

	free(socket);

	while(1){
		int cod_op = recibir_operacion(socket_cliente);

		switch (cod_op) {
		case OBTENER_INSTRUCCION:
			break;
		case OBTENER_CONTEXTO:
			break;
		case ACTUALIZAR_CONTEXTO:
			break;

		default:
			log_warning(memory_logger, "Operacion desconocida para CPU");
			break;
		}
	}

	//log_warning(memory_logger, "CPU desconectada");
	//liberar_conexion(socket_cliente); 

}

void* atender_scheduler(void* socket){
	int socket_scheduler = *(int *) socket;

	free(socket);

	while(1){
		
		int cod_op = recibir_operacion(socket_scheduler);
		printf("%d",cod_op);

		switch (cod_op) {
			case CREAR_PROCESO:
				
			    t_list* datos = recibir_paquete(socket_scheduler);
			    int* pid =list_get(datos,0);

			    char* path_relativo = list_get(datos,1);
				printf("%s",path_relativo);
			
			    char* path_completo =malloc(strlen(SCRIPTS_BASEPATH)+strlen(path_relativo) + 2);
			    sprintf(path_completo, "%s/%s",SCRIPTS_BASEPATH,path_relativo);

				t_proceso* nuevo = malloc(sizeof(t_proceso));
			    nuevo->pid = *pid;
			    nuevo->path_instrucciones = path_completo;
			    nuevo->contexto = crear_contexto_vacio();
				log_info(memory_logger,"llegue aca");
			    pthread_mutex_lock(&mutex_procesos);
			    list_add(lista_procesos,nuevo);
			    pthread_mutex_unlock(&mutex_procesos);

			    log_info(memory_logger,"## PID: %d - Proceso creado", *pid);

			    list_destroy_and_destroy_elements(datos,free);

				break;
			case CREAR_SEGMENTO:
				break;
			case ELIMINAR_SEGMENTO:
				break;

			default:
				log_warning(memory_logger, "Operacion desconocida para CPU");
				break;
		}
	}

	//log_warning(memory_logger, "CPU desconectada");
	//liberar_conexion(socket_cliente); 

}

t_contextoEjecucion* crear_contexto_vacio(){
	t_contextoEjecucion* ctx = malloc(sizeof(t_contextoEjecucion));
	ctx->PC = 0;
	ctx->registros.AX = 0;
	ctx->registros.BX = 0;
	ctx->registros.CX = 0;
	ctx->registros.DX = 0;
	ctx->registros.EAX = 0;
	ctx->registros.EBX = 0;
	ctx->registros.ECX = 0;
	ctx->registros.EDX = 0;
	ctx->registros.SI = 0;
	ctx->registros.DI = 0;
	ctx->tabla_segmentos = list_create();
	return ctx;
}







