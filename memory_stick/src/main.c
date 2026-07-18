#include <utils/hello.h>
#include <utils/conexion.h>

void* espacio_memoria = NULL;
int cantidad_memoria;
int delay_memoria;
t_log* logger_stick;
t_config* config;
uint32_t mi_offset_base;
void* atender_cliente(void*);
void* atender_cpu(void*);
void* atender_pedidos_km(void*);
void procesar_lectura_memoria(int);
void procesar_escritura_memoria(int);

sem_t sem_offset;
pthread_mutex_t mutex_offset_obtenido=PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_espacio_memoria= PTHREAD_MUTEX_INITIALIZER;
int main(int argc, char* argv[]) {

	if(argc < 3) {
        fprintf(stderr, "Uso: %s [ArchivoConfig] [CantidadMemoria]\n", argv[0]);
        return EXIT_FAILURE;
    }
	char* archivo_config = strdup(argv[1]);
    cantidad_memoria = atoi(argv[2]);

	espacio_memoria = malloc(cantidad_memoria);
    memset(espacio_memoria, 0, cantidad_memoria);
	
	sem_init(&sem_offset,0,0);
	

    logger_stick = log_create("memory_stick.log","MEMORY_STICK_LOGGER",1,LOG_LEVEL_INFO);
    config= config_create(archivo_config);
	delay_memoria = config_get_int_value(config,"MEMORY_DELAY");

    //Cliente
    char* ip_memory = config_get_string_value(config,"IP_MEMORY");
    char *puerto_kernel_memory= config_get_string_value(config,"PUERTO_MEMORY");
    int conexion = crear_conexion_con_reintentos(ip_memory,puerto_kernel_memory,MEMORY_STICK,
        logger_stick, "Kernel Memory", 30, 1000);
	if(conexion == -1) {
		return EXIT_FAILURE;
	}
	uint32_t tamanio_enviar = (uint32_t) cantidad_memoria;
	log_info(logger_stick,"## Conectado a Kernel Memory");

	pthread_t hilo_km;
    pthread_create(&hilo_km, NULL, atender_pedidos_km, &conexion);
    pthread_detach(hilo_km);
	
	char* puerto_escucha= config_get_string_value(config,"PUERTO_ESCUCHA");
	
	

	// Enviar puerto (primero largo, luego string)
	int puerto_len = strlen(puerto_escucha) + 1;
	send(conexion, &puerto_len, sizeof(uint32_t), 0);
	send(conexion, puerto_escucha,puerto_len, 0);
	//enviar ip PROPIA: es la direccion donde las CPUs van a conectarse a este stick,
	//no la de Kernel Memory (solo coinciden cuando todo corre en la misma maquina)
	char* ip_propia;
	if (config_has_property(config, "IP_MEMORY_STICK")) {
		ip_propia = config_get_string_value(config, "IP_MEMORY_STICK");
	} else {
		ip_propia = ip_memory;
		log_warning(logger_stick,
			"Falta IP_MEMORY_STICK en el config: anuncio %s a las CPUs (solo valido si corro en la misma maquina que Kernel Memory).",
			ip_propia);
	}
	int ip_len = strlen(ip_propia) + 1;
	send(conexion, &ip_len, sizeof(int), 0);
	send(conexion, ip_propia, ip_len, 0);

	//enviar tamanio
	send(conexion, &tamanio_enviar, sizeof(uint32_t), 0);

	sem_wait(&sem_offset);
    //Servidor

    
    int server_memory_stick = iniciar_servidor(logger_stick,puerto_escucha,"Memory stick conectado");
	log_info(logger_stick, "Servidor listo para recibir al socket_cliente (Cpu)");

	while (1) {
		int socket_cliente = esperar_cliente(server_memory_stick,logger_stick,"Se conecto un socket_cliente");
		int* socket_cliente_ptr = malloc(sizeof(int));

		*socket_cliente_ptr =socket_cliente;

		pthread_t nuevo_cliente;
		pthread_create(&nuevo_cliente,NULL,atender_cliente,socket_cliente_ptr);
		pthread_detach(nuevo_cliente);
	}

return EXIT_SUCCESS;    
}

void* atender_cliente(void* socket_ptr){
	int socket_cliente = *(int*) socket_ptr;
	
	free(socket_ptr);

	int cod_op = recibir_operacion(socket_cliente);
		switch (cod_op) {
		case CPU:{
			int id_cpu = recibir_id(socket_cliente);
			log_info(logger_stick,"## CPU %d Conectada", id_cpu);

			int* socket_para_cpu = malloc(sizeof(int));
            *socket_para_cpu = socket_cliente;

			pthread_t hilo_cpu;
			pthread_create(&hilo_cpu,NULL,atender_cpu,socket_para_cpu);
			pthread_detach(hilo_cpu);
			break;
		}

		case -1:
			log_error(logger_stick, "el socket_cliente se desconecto. Terminando servidor");
			return NULL;
		default:
			log_warning(logger_stick,"Operacion desconocida. No quieras meter la pata");
			break;
		}
	return EXIT_SUCCESS;
	}

void* atender_cpu(void* socket){
	int socket_cliente = *(int *)socket;
	free(socket);
	while(1){
		int cod_op = recibir_operacion(socket_cliente);

		if(cod_op == -1){
			log_warning(logger_stick, "Se desconecto una CPU");
			close(socket_cliente);
			return NULL;
		}
		switch (cod_op) {
			case CPU_LEER_MEMORIA:{
				//leer en memory stick
				procesar_lectura_memoria(socket_cliente);
				break;
				}

			case CPU_ESCRIBIR_MEMORIA:{
				//escribir en memory stick
				procesar_escritura_memoria(socket_cliente);
				break;
			}
			default:
                log_warning(logger_stick, "Operación desconocida del CPU: %d", cod_op);
                break;
		}
	}
}

void* atender_pedidos_km(void* arg) {
    int socket_km = *(int*)arg;
    
    while(1) {
        int cod_op = recibir_operacion(socket_km);
        
        switch (cod_op) {
            case KERNEL_LEER_MEMORIA:
                // Lógica de lectura pedida por el KM (Syscalls STDOUT)
				procesar_lectura_memoria(socket_km);
                break;
            case KERNEL_ESCRIBIR_MEMORIA:
                // Lógica de escritura pedida por el KM (Syscalls STDIN)
				procesar_escritura_memoria(socket_km);
                break;
			
			case OFFSET_MEMORY_STICK:{
				t_list* paquete_offset= recibir_paquete(socket_km);
				uint32_t* offset=list_get(paquete_offset,0);
				pthread_mutex_lock(&mutex_offset_obtenido);
					mi_offset_base =*offset;
				pthread_mutex_unlock(&mutex_offset_obtenido);

				list_destroy_and_destroy_elements(paquete_offset,free);

				sem_post(&sem_offset);
				break;
			}
            case -1:
                log_error(logger_stick, "Kernel Memory se desconectó. Abortando.");
                // Sin KM este stick no puede operar; si solo muriera este hilo,
                // el main quedaria colgado para siempre en sem_wait(&sem_offset).
                exit(EXIT_FAILURE);
            default:
                log_warning(logger_stick, "Operación desconocida del KM: %d", cod_op);
                break;
        }
    }
    return NULL;
}

void procesar_lectura_memoria(int socket_peticion) {
    t_list* paquete_leer = recibir_paquete(socket_peticion);
    uint32_t dir_fisica_global = *(uint32_t*) list_get(paquete_leer,0);
    uint32_t tamanio_a_leer = *(uint32_t*) list_get(paquete_leer,1);
    list_destroy_and_destroy_elements(paquete_leer, free);

    void* buffer = malloc(tamanio_a_leer);

	pthread_mutex_lock(&mutex_offset_obtenido);
    	uint32_t dir_fisica_local = dir_fisica_global - mi_offset_base;
    pthread_mutex_unlock(&mutex_offset_obtenido);

	log_info(logger_stick, "## Lectura de %u bytes", tamanio_a_leer);

	if (dir_fisica_local + tamanio_a_leer > cantidad_memoria) {
    log_error(logger_stick, "Acceso fuera de rango: local=%u tam=%u cap=%u",
              dir_fisica_local, tamanio_a_leer, cantidad_memoria);
    
    exit(EXIT_FAILURE);
	}
    // Acá usamos (char*) para que pase de 1 byte a 1 byte
	pthread_mutex_lock(&mutex_espacio_memoria);
    	memcpy(buffer, (char*) espacio_memoria + dir_fisica_local, tamanio_a_leer);
	pthread_mutex_unlock(&mutex_espacio_memoria);
	
	usleep(delay_memoria*1000);
	//confirmacion
    t_paquete* paquete_lectura = crear_paquete(MEMORIA_LEIDA);
    agregar_a_paquete(paquete_lectura, buffer, tamanio_a_leer);
    enviar_paquete(paquete_lectura, socket_peticion);
    
    eliminar_paquete(paquete_lectura);
    free(buffer);
}

void procesar_escritura_memoria(int socket_peticion){
	t_list* paquete_recibido = recibir_paquete(socket_peticion);
	uint32_t dir_fisica_global = *(uint32_t*) list_get(paquete_recibido,0); 
	void* valor_a_escribir=list_get(paquete_recibido,1);
	uint32_t tamanio_a_escribir= *(uint32_t*) list_get(paquete_recibido,2);

	
	log_info(logger_stick, "## Escritura de %u bytes", tamanio_a_escribir);

	pthread_mutex_lock(&mutex_offset_obtenido);
		uint32_t dir_fisica_local = dir_fisica_global - mi_offset_base;
	pthread_mutex_unlock(&mutex_offset_obtenido);

	if (dir_fisica_local + tamanio_a_escribir > cantidad_memoria) {
		log_error(logger_stick, "Acceso fuera de rango: local=%u tam=%u cap=%u",
		dir_fisica_local, tamanio_a_escribir, cantidad_memoria);

		exit(EXIT_FAILURE);
	}

	pthread_mutex_lock(&mutex_espacio_memoria);
		memcpy((char*) espacio_memoria+dir_fisica_local, valor_a_escribir,tamanio_a_escribir);
	pthread_mutex_unlock(&mutex_espacio_memoria);

	list_destroy_and_destroy_elements(paquete_recibido,free);
	usleep(delay_memoria*1000);
	//confirmacion
	t_paquete* paquete_escritura = crear_paquete(MEMORIA_ESCRITA);
	enviar_paquete(paquete_escritura, socket_peticion);				
	eliminar_paquete(paquete_escritura);
}