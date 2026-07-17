#include "inicializador.h"
#include "atender_cpu.h"
#include "atender_scheduler.h"
#include "atender_memory_stick.h"
#include "atender_swap.h"
pthread_mutex_t mutex_huecos_libres=PTHREAD_MUTEX_INITIALIZER;
int main(int argc, char* argv[]) {
	
	if(argc < 2){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}

	archivo_config = strdup(argv[1]);
	
	incializar_logs();
	incializar_config();
    lista_procesos=list_create();
	lista_cpus= list_create();
	lista_memory_stick=list_create(); 
	lista_huecos_libres = list_create();

	//Iniciar Conexion de servidor
	server_kernel_memory = iniciar_servidor(memory_logger,PUERTO_ESCUCHA,"Kernel conectado");
	log_info(memory_logger, "Servidor listo para recibir a los clientes");


	//recv(server_kernel_memory,quien,  sizeof(t_modulo), 0);
	while(1){
		int socket_cliente = esperar_cliente(server_kernel_memory,memory_logger,"Se conecto un cliente");

		int* socket_cliente_ptr = malloc(sizeof(int));
		*socket_cliente_ptr = socket_cliente;

		pthread_t hilo_clientes;
		pthread_create(&hilo_clientes,NULL,atender_cliente,socket_cliente_ptr);
		pthread_detach(hilo_clientes);
	}
	return EXIT_SUCCESS;    


}

void *atender_cliente(void* socket){

	int socket_cliente = *(int*) socket;
	free(socket);

	int cod_op_handshake = recibir_operacion(socket_cliente);

	switch (cod_op_handshake) {

	case CPU:
		int id_cpu = recibir_id(socket_cliente);
		log_info(memory_logger,"## CPU %d Conectada", id_cpu);
	
		t_cpu_km* cpu = malloc(sizeof(t_cpu_km));
		cpu->socket_cpu= socket_cliente;
		cpu->id_cpu = id_cpu;

		pthread_mutex_lock(&mutex_lista_cpus);
			list_add(lista_cpus,cpu);
		pthread_mutex_unlock(&mutex_lista_cpus);

		pthread_t hilo_cpu;
		pthread_create(&hilo_cpu,NULL,atender_cpu,cpu);
		pthread_detach(hilo_cpu);

		break;
	case MEMORY_STICK:{
		t_memory_stick* info = malloc(sizeof(t_memory_stick));

		uint32_t tamanio;

		int puerto_len,ip_len;

		uint32_t offset;

		pthread_mutex_lock(&mutex_lista_ms);

			offset =0;

			if(list_size(lista_memory_stick) >0){
				t_stick_km* ultimo = list_get(lista_memory_stick,list_size(lista_memory_stick)-1);

				offset= ultimo->info->offset_base+ultimo->info->tamanio;
			}

			recv(socket_cliente, &puerto_len, sizeof(int), MSG_WAITALL);
			info->puerto = malloc(puerto_len);
			recv(socket_cliente, info->puerto, puerto_len, MSG_WAITALL);

			recv(socket_cliente, &ip_len, sizeof(int), MSG_WAITALL);
			info->ip = malloc(ip_len);
			recv(socket_cliente, info->ip, ip_len, MSG_WAITALL);

			recv(socket_cliente, &tamanio, sizeof(uint32_t), MSG_WAITALL);
			info->id = contador_ms++;
			info->socket = socket_cliente;
			info->offset_base = offset;
			info->tamanio = tamanio;

			// Wrapper local del KM con las primitivas de sincronización
			t_stick_km* stick = malloc(sizeof(t_stick_km));
			stick->info = info;
			pthread_mutex_init(&stick->mutex, NULL);
			sem_init(&stick->sem_respuesta, 0, 0);
			stick->respuesta = NULL;
			stick->conectado = true;

			list_add(lista_memory_stick,stick);
			//free(stick)
			//free(hueco_libre)
			//free()

		pthread_mutex_unlock(&mutex_lista_ms);

		t_paquete* paquete_offset = crear_paquete(OFFSET_MEMORY_STICK);
		agregar_a_paquete(paquete_offset,&offset,sizeof(uint32_t));
		enviar_paquete(paquete_offset,socket_cliente);
		eliminar_paquete(paquete_offset);


		t_hueco_libre* huecolibre = malloc(sizeof(t_hueco_libre));
		huecolibre->base = offset;
		huecolibre->tamanio = tamanio;

		pthread_mutex_lock(&mutex_huecos_libres);
			huecolibre->id_stick = list_size(lista_huecos_libres);

			if(list_is_empty(lista_huecos_libres)){
				
				list_add(lista_huecos_libres,huecolibre);

			}else {
				t_hueco_libre* ultimo = list_get(lista_huecos_libres,list_size(lista_huecos_libres)-1);

				if(ultimo->base + ultimo->tamanio == offset){
					ultimo->tamanio += huecolibre->tamanio;
					//se podría liberar antes el malloc y poner que sume el "tamanio"
					free(huecolibre);
				}else {

					list_add(lista_huecos_libres,huecolibre);
				}
			}
		pthread_mutex_unlock(&mutex_huecos_libres);

		//creo que deberia ver algo con los espacios libres
		//capaz falten mutex, si otros trabajan con la lista

		log_info(memory_logger,"## Memory Stick de %d bytes Conectada",tamanio);
		log_info(memory_logger,"## Memory Stick de %d bytes Conectada",info->id);
					
		//me falta notificar al scheduler, lo hago mas tarde

		//notifico a los cpus			
		pthread_mutex_lock(&mutex_lista_cpus);
		
			for(int i = 0; i < list_size(lista_cpus); i++) {

				t_cpu_km* cpu_conectada = list_get(lista_cpus, i);
				enviar_info_memory_stick(stick->info, cpu_conectada->socket_cpu);
			}

		pthread_mutex_unlock(&mutex_lista_cpus);

		if(socket_scheduler_global != -1){
			t_paquete* notificar_scheduler = crear_paquete(AGREGO_MEMORIA);
			enviar_paquete(notificar_scheduler,socket_scheduler_global);
			eliminar_paquete(notificar_scheduler);
		}

		// Hilo lector dedicado: único lector de este socket (patrón atender_memory)
		pthread_t hilo_ms;
		pthread_create(&hilo_ms, NULL, atender_memory_stick, stick);
		pthread_detach(hilo_ms);
		break;
	}
	case SWAP:{
		//el swap envia un PAQUETE con [tamanio_total, block_size]
		recibir_operacion(socket_cliente);
		t_list* datos_swap = recibir_paquete(socket_cliente);
		swap_tamanio_total = *(int*) list_get(datos_swap, 0);
		swap_block_size = *(int*) list_get(datos_swap, 1);
		list_destroy_and_destroy_elements(datos_swap, free);

		socket_swap = socket_cliente;
		inicializar_bitmap_swap();

		log_info(memory_logger,"## Se conectó el módulo SWAP - Tamaño: %d - Bloque: %d", swap_tamanio_total, swap_block_size);

		break;
	}
	case KERNEL_SCHEDULER:

		log_info(memory_logger,"## Se conecto Kernel Scheduler - FD del socket:%d", socket_cliente );
		socket_scheduler_global = socket_cliente;

		int* socket_para_scheduler = malloc(sizeof(int));
		*socket_para_scheduler = socket_cliente;
		
		pthread_t hilo_scheduler;
		pthread_create(&hilo_scheduler,NULL,atender_scheduler,socket_para_scheduler);
		pthread_detach(hilo_scheduler);

		break;
	case -1:
		log_error(memory_logger, "No existe Handshake");
		return NULL;
	default:
		log_warning(memory_logger,"Handshake Desconocido");
		liberar_conexion(socket_cliente);
		break;
	}
	
	return EXIT_SUCCESS;
}


/*Suspension de proceso
	Se deben mover todo los segmentos  de la memoria stick a bloques dentro del modulo SWAp
	Se mueve de a 1 segmento y se libera la memoria una vez que el mismo se encuentre copiada

	... criterios de movimiento de cada segmentos 

*/

/*Finalizacion de proceos
	Esta operacion se utiliza para finalizar el proceso
	Se recibe un PID y se libera todo los segmentos asociados al proceso
	y todas las estructuras asociadas al mismo

*/

//Copiar contexto de ejecución del Kernel scheduler
//Enviar y recibir el contexto de ejecución desde y hacia la CPU

//Enviar la dirección de los archivos de CPU
//por cada PID se tiene un archivo pseudocodigo
//Asociar un PID por Archivo pseudocidog

//Enviar instrucciones a la CPU

//la memoria seria con segmentación pura, por cada PID se tiene una base y limite
//Definir un tamaño global que se ira aumentando el tamaño maximo de la memoria total
//notificar al scheduler que dispone de mas memoria

//Creacion de proceso
/*
	se va a recibir un PID y el path de un archivo de instrucciones
	debera crear el contexto de ejecución del proceso, inicializando los registro en 0

*/