#include "inicial.h"
#include "planificador.h"
#include "extra.h"

int main(int argc, char* argv[]) {

	if(argc < 3){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
	archivo_config = strdup(argv[1]);

// INICIAMOS LOG Y CONFIG

    scheduler_config = config_create(archivo_config);
    char* log_level_str = config_get_string_value(scheduler_config,"LOG_LEVEL");
    scheduler_logger = log_create("kernel_scheduler.log","KERNEL_SCHEDULER_LOGGER",1,log_level_from_string(log_level_str));

// PARTE CLIENTE (cliente del memory)

    ip_memory = config_get_string_value(scheduler_config,"IP_MEMORY");
    puerto_kernel_memory = config_get_string_value(scheduler_config,"PUERTO_MEMORY");

    conexion_memory = crear_conexion_con_reintentos(ip_memory,puerto_kernel_memory,KERNEL_SCHEDULER,
        scheduler_logger, "Kernel Memory", 30, 1000);
    if(conexion_memory == -1) {
        return EXIT_FAILURE;
    }

	log_info(scheduler_logger,"## Conectado a Kernel Memory");
	inicializar_atencion_memory(conexion_memory);
	inicializar_planificadores(); //crea las colas e incia los semaforos

//  PARTE SERVIDOR
//  Cliente CPU y IO
//  El listen se abre ANTES de crear_proceso (que bloquea esperando a Memory):
//  las conexiones de CPU/IO quedan encoladas en el backlog hasta el loop de accept,
//  en vez de recibir ECONNREFUSED durante esa espera.

    puerto_escucha = config_get_string_value(scheduler_config,"PUERTO_ESCUCHA");

    server_kernel_scheduler= iniciar_servidor(scheduler_logger,puerto_escucha,"Scheduler conectado");

	crear_proceso(argv[2],0); //PROCESO INICIAL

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
	free(socket); // el puntero fue malloc'd en main y ya no se usa

	int cod_op_handshake = recibir_operacion(socket_cliente);

//HANDSHAKE (UNICA VEZ)

	switch (cod_op_handshake) {

		case CPU:
			int id_cpu = recibir_id(socket_cliente);
			log_info(scheduler_logger,"## CPU %d Conectada", id_cpu);
			t_cpu* cpu_a_agregar = malloc(sizeof(t_cpu));
			cpu_a_agregar->socket_cpu = socket_cliente;
			cpu_a_agregar->estado_ocupacion=0;
			cpu_a_agregar->pid_ejecutandose=-1;
			cpu_a_agregar->id_rafaga=0;
			cpu_a_agregar->pid_desalojante=-1;
			cpu_a_agregar->prioridad_desalojante=-1;
			pthread_mutex_lock(&mutex_cpus);
			list_add(lista_cpus,cpu_a_agregar);
			pthread_mutex_unlock(&mutex_cpus);
			sem_post(&sem_cpu_libre);
			pthread_t hilo_cpu;
			pthread_create(&hilo_cpu,NULL,atender_cpu,cpu_a_agregar);
			pthread_detach(hilo_cpu);
    
			break;

		case IO: {
            char* tipo_io = recibir_string(socket_cliente);
            log_info(scheduler_logger, "## IO conectada - Tipo: %s", tipo_io);
            
            pthread_mutex_lock(&mutex_lista_tipos);
            bool mismo_tipo(void* elem) { 
                return strcmp(((t_io_manager*)elem)->tipo, tipo_io) == 0; 
            }
            t_io_manager* manager = list_find(lista_tipos_io, mismo_tipo);
            
            if (manager == NULL) {
                manager = malloc(sizeof(t_io_manager));
                manager->tipo = strdup(tipo_io);
                manager->cola_espera = queue_create();
                sem_init(&manager->sem_peticiones, 0, 0);
                pthread_mutex_init(&manager->mutex_cola, NULL);
                list_add(lista_tipos_io, manager);
            }
            pthread_mutex_unlock(&mutex_lista_tipos);

            
            t_io* io_nueva = malloc(sizeof(t_io));
            io_nueva->socket_io = socket_cliente;
            io_nueva->tipo = strdup(tipo_io);
            io_nueva->manager_tipo = manager; 

            
            pthread_t hilo_io;
            pthread_create(&hilo_io, NULL, hilo_atender_io, (void*)io_nueva);
            pthread_detach(hilo_io);

            free(tipo_io); // recibir_string devuelve heap; ya se duplicó en manager/io_nueva
            break;
        }
			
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
