#include "inicializador.h"

uint32_t tamanioMax =0 ;

int main(int argc, char* argv[]) {
	
	if(argc < 2){
		printf("Uso: %s [archivo config\n]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
	archivo_config = strdup(argv[1]);
	
	incializar_logs();
	incializar_config();
    lista_procesos=list_create();
	//lista_memory_stick=list_create(); 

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
		
			int* socket_para_cpu = malloc(sizeof(int));
            *socket_para_cpu = socket_cliente;

			pthread_t hilo_cpu;
			pthread_create(&hilo_cpu,NULL,atender_cpu,socket_para_cpu);
			pthread_detach(hilo_cpu);

			break;
		case MEMORY_STICK:

			uint32_t tamanio;

            recv(socket_cliente, &tamanio, sizeof(uint32_t), MSG_WAITALL);
			//tamanioMax +=tamanio;
			
			uint32_t offset =0;
			if(list_size(lista_memory_stick) >0){
				t_memory_stick* ultimo = list_get(lista_memory_stick,list_size(lista_memory_stick)-1);

				offset= ultimo->offset_base+ultimo->tamanio;
			}

			t_memory_stick* stick = malloc(sizeof(t_memory_stick));
			stick->id = list_size(lista_memory_stick);
			stick->socket = socket_cliente;
			stick->offset_base = offset;
			stick->tamanio = tamanio; 
			list_add(lista_memory_stick,stick);

			t_hueco_libre* huecolibre = malloc(sizeof(t_hueco_libre));
			huecolibre->id = list_size(lista_huecos_libres);
			huecolibre->base = offset;
			huecolibre->tamanio = tamanio;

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

			//creo que deberia ver algo con los espacios libres
			//capaz falten mutex, si otros trabajan con la lista

			log_info(memory_logger,"## Memory Stick de <TAMANIO> bytes Conectada");
						
			//me falta notificar al scheduler, lo hago mas tarde

			break;
		case SWAP:
			log_info(memory_logger,"Se conecto una SWAP");
			break;
		case KERNEL_SCHEDULER:

			log_info(memory_logger,"## Se conecto Kernel Scheduler - FD del socket:%d", socket_cliente );
			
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

t_hueco_libre* seleccionar_hueco(uint32_t tamanio){

	t_hueco_libre* elegido = NULL;

	bool es_best = strcmp(ALLOCATION_STRATEGY, "BEST") ==0;

	for(int i=0; i< list_size(lista_huecos_libres); i++){
		t_hueco_libre* elemento = list_get(lista_huecos_libres, i);

		if(elemento->tamanio < tamanio) continue;

		if(elegido == NULL){
			elegido = elemento;
			continue;
		}
		//Si es el agoritmo best daria el mas chico
		//hueco libre mas pequeño que sea suficiente
		//aumenta la fragmentación externa
		if(es_best && (elemento->tamanio < elegido->tamanio )) elegido = elemento; 
		//claramente si no lo es, usa el worst 
		//hueco libre mas grande disponible
		//utiliza los huecos de espacio mas grandes
		if(!es_best && (elemento->tamanio > elegido->tamanio)) elegido = elemento; 
	}

	return elegido;
}

//Creación de segmento
/*
	crear un segmento de kernel memory, recibe el PID del proceso, un ID de segmento y 
	el tamaño que debe tener el nuevo segmento
	... tiene muchos matices

*/


int crear_segmento(int pid, int id_segmento, uint32_t tamanio,int socket_scheduler){
	
	if(tamanio > (uint32_t)SEGMENT_MAX_SIZE){
		log_error(memory_logger,"...");

		return -1;
	}

	t_hueco_libre* huecoLibre = seleccionar_hueco(tamanio);

	//Es cuando surge la compactación
	if (huecoLibre ==NULL){
		//No tenemos un hueco contiguo

		uint32_t memoria_libre = tamanioMemoriaLibre();

		if(memoria_libre >= tamanio){

			log_info(memory_logger, "sin espacio, solicitar compactacion");

			t_paquete* paquete = crear_paquete(SOLICITAR_COMPACTACION);

			enviar_paquete(paquete,socket_scheduler);
			eliminar(paquete);

		}		

	}

	t_segmento* segmento = malloc(sizeof(t_segmento));
	segmento->id_segmento = id_segmento;
	segmento->base = huecoLibre->base;
	segmento->limite = huecoLibre->base + tamanio;
	//Es posible que tenga que modificar el limite o tamanio si 
	//no se logra entender bien donde se guardan las cosas

	//eliminar hueco disponible de la lista de huecos libres
	//Es cuando el tamaño del hueco libre es ocupado por todo el tamaño del segmento
	if(huecoLibre->tamanio == tamanio){
		
		bool ese_hueco(void* elemento ){
			return elemento == huecoLibre;
		}

		list_remove_and_destroy_by_condition(lista_huecos_libres,ese_hueco,free);
	}else {
		//el hueco es mas grande, se achica el hueco

		huecoLibre->base +=tamanio;
		huecoLibre->tamanio -=tamanio;
	}

	t_proceso* proceso = buscar_proceso(pid);

	//se mando el segmento a la tabla de procesos
	list_add(proceso->contexto->tabla_segmentos,segmento);

	log_info(memory_logger,"...",);


	return 0;

}

uint32_t tamanioMemoriaLibre() {

	uint32_t tamanioLibre =0;
	//Creo que faltaria un mutex
	for(i=0;list_size(lista_huecos_libres);i++){
		
		t_hueco_libre* hueco = list_get(lista_huecos_libres,i);

		tamanioLibre += hueco->tamanio;
	}

	return tamanioLibre;
}


//Funcion para calcular tamanio de huecos libres

//Eliminacion de segmento
/*
	Se recibe como paraemtro el PiD y el ID del segmento a eliminar
	Se eliminar dicha entrada en la tabla de segmentos del proceso
	Se marca como espacio libre en la memoria
*/

bool mismo_seg(void* elemento){
	return ((t_segmento*)elemento)->id_segmento == id_segmento;
}

void elimnar_segmento(int pid, int id_segmento){

	t_proceso* proceso = buscar_proceso(pid);

	t_segmento* seg = list_remove_by_condition(proceso->contexto->tabla_segmentos, mismo_seg);

	t_hueco_libre* hueco_libre = malloc(sizeof(t_hueco_libre));
	hueco_libre->base = seg->base;
	hueco_libre->tamanio = seg->limite - seg->base;
	//Tengo que ver bien como reacciona esto de limite y tamanio

	t_hueco_libre* hueco_izq= NULL;

	for(int i=0; i<list_size(lista_huecos_libres);i++){
		t_hueco_libre* hueco= list_get(lista_huecos_libres,i);

		if(hueco->base + hueco->tamanio == hueco_libre->base){
			hueco_izq = hueco;
			break;
		}

	}

	t_hueco_libre* hueco_der= NULL;
	for(int i=0; i<list_size(lista_huecos_libres);i++){
		t_hueco_libre* hueco =list_get(lista_huecos_libres,i);

		if(hueco_libre->base + hueco_libre->tamanio == hueco->base){
			hueco_der = hueco;
			break;
		}
	}


	//fusionar
	if(hueco_izq != NULL && hueco_der!= NULL){
		
		hueco_izq->tamanio += (hueco_libre->tamanio + hueco_der->tamanio);
		
		bool mismo_der(void* elemento){
			return elemento == hueco_der; 
		}

		lista_remove_and_destroy_by_condition(lista_huecos_libres,mismo_der,free);

		free(hueco_libre);

	}else if (hueco_izq != NULL){
		hueco_izq->tamanio += hueco_libre->tamanio;
		free(hueco_libre);

	} else if(hueco_der != NULL){

		hueco_libre->tamanio += hueco_der->tamanio;

		bool mismo_der(void* elemento){
			return elemento == hueco_der; //no se si lo tomara
			//capaz tenga que transformarlo a la estructura esa
		}

		list_remove_and_destroy_by_condition(lista_huecos_libres, mismo_der,free);

		list_add(lista_huecos_libres,hueco_libre);

	}else{
		list_add(lista_huecos_libres, hueco_libre);
	}

	free(seg);

}


t_memory_stick* busca_stick(uint32_t dir_fisica){

	for(int i=0; i<list_size(lista_memory_stick);i++){
	
		t_memory_stick* stick=list_get(lista_memory_stick,i);

		if(dir_fisica <= stick->offset_base + stick->tamanio){
			return stick;
		}

	}

	return NULL;

}

void leer_dato(uint32_t dir_fisica, uint32_t tamanio ){

	void* buffer =malloc(tamanio);
	
	unint32_t leido =0;

	while(leido < tamanio){

		t_memory_stick* stick =buscar_stick(dir_fisica + leido);

		if (stick == NULL){
			free(buffer);
			return;
		}

		uint32_t disponible_en_stick = (stick->offset_base + stick->tamanio) - dir_fisica;

		uint32_t leer =MIN(tamanio - leido,disponible_en_stick);

		//llevar eso a memory stick
		t_paquete* paquete = crear_paquete(LEER_MEMORIA);
		uint32_t dir_mandar = dir_fisica + leido;
		agregar_a_paquete(paquete, &dir_mandar, sizeof(uint32_t));
		agregar_a_paquete(paquete,&leer, sizeof(uint32_t));
		enviar_paquete(paquete, stick->socket); //luego veo esto, esta bien el socket o puerto ?
		eliminar_paquete(paquete);
		
		//aca viene stick
		t_list* respuesta = recibir_paquete(stick->socket);
		void* byte_leidos = list_get(respuesta,0);
		memcpy((char*)buffer + leido, byte_leidos,leer);
		//memcpy (destino, origne, cantidad de bytes);
		list_destroy_and_destroy_elements(respuesta,free);

		leido += leer;

	}

	//capaz esto lo ponga en el switch 
	log_info(memory_logger, "PID...");

	//Esto lo toma el scheduler (falta esto )
	t_paquete* paquete_respuesta = crear_paquete(MEMORIA_LEIDA);
    agregar_a_paquete(paquete_respuesta, buffer, tamanio);
    enviar_paquete(paquete_respuesta, socket_scheduler);
    eliminar_paquete(paquete_respuesta);

	free(buffer);


}


//Suspension de proceso
/*
	Se deben mover todo los segmentos  de la memoria stick a bloques dentro del modulo SWAp
	Se mueve de a 1 segmento y se libera la memoria una vez que el mismo se encuentre copiada

	... criterios de movimiento de cada segmentos 

*/

//Finalizacion de proceos
/*
	Esta operacion se utiliza para finalizar el proceso
	Se recibe un PID y se libera todo los segmentos asociados al proceso
	y todas las estructuras asociadas al mismo

*/

//lectura de datos
/*
	Va a estar asociada a un pedido directo de scheduler
	va a oficar de intermedario entre la IO de tipo STDOUT y el Memory
	pidiendole los bytes determinados que se encuentra almacenada en uno o varios memory stick

	se recibe como parametros
	*direccion fisica y tamaño a leer

	Se necesita una traducción de la dirección logica a fisica 


*/

//Escritura de datos
/*
	va a estar asociada a un pedido directo kernel scheduler
	que comienza la IO de tipo STDIN

	pidiendole que escriba una serie de bytes en uno o varios memory stick

	recibe una direccion fisica y una cantidad de bytes a escribir

	se necesita la traducción de la dirección logica a fisica 

*/

void escribir_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido){

	uint32_t escrito =0;

	while(escrito < tamanio){

		t_memory_stick* stick = buscar_stick(dir_fisica+escrito);

        if (stick == NULL){
            return;
        }

		uint32_t disponible_en_stick = (stick->offset_base + stick->tamanio) - dir_fisica;

		uint32_t escribir = min(tamanio-escrito, disponible_stick);

		//pa stick
		t_paquete* paquete = crear_paquete(ESCRIBIR_MEMORIA);
		uint32_t dir_mandar = dir_fisica + escrito;

		agregar_a_paquete(paquete,&dir_mandar, sizeof(uint32_t));
		agregar_a_paquete(paquete, (char*)contenido + escrito);
		agregar_a_paquete(paquete, &escribir,sizeof(uint32_t));

		enviar_paquete(paquete, stick->socket);
		eliminar_paquete(paquete);

		//vendria algo de stick ?
		recibir_paquete(stick->socket);
		//luego agrego lo que faltaría

	}

	log_info(memory_logger,"..");

	t_paquete* respuesta =crear_paquete(MEMORIA_ESCRITA);
	//faltaria enviarle datos ??
	enviar_paquete(respuesta,socket_scheduler);
	eliminar_paquete(respuesta);

}




void* atender_cpu(void* socket){
	int socket_cliente = *(int *)socket;
	
	free(socket);
	//int* socket_cliente = socket;


	while(1){
		int cod_op = recibir_operacion(socket_cliente);
		switch (cod_op) {
		case OBTENER_INSTRUCCION:
			buscar_instruccion(socket_cliente);
			break;
			
		case OBTENER_CONTEXTO:
			obtener_contexto(socket_cliente);
			break;

		case ACTUALIZAR_CONTEXTO:
			actualizar_contexto(socket_cliente);
			break;
		
		case -1:
			
			log_error(memory_logger, "el cliente se desconecto. Terminando servidor");
			exit(EXIT_FAILURE);
			break;
		default:
			log_warning(memory_logger, "Operacion desconocida para CPU");
			break;
		}
	}

	//log_warning(memory_logger, "CPU desconectada");
	//liberar_conexion(socket_cliente); 

}

void buscar_instruccion(int socket_cliente) {
    t_list* datos = recibir_paquete(socket_cliente);
    u_int32_t* pc  = list_get(datos, 0);
    int* pid = list_get(datos, 1);

    int valor_pc  = *pc;
    int valor_pid = *pid;
    list_destroy_and_destroy_elements(datos, free);

    log_info(memory_logger, "Buscando proceso PID: %d PC: %d", valor_pid, valor_pc);

	pthread_mutex_lock(&mutex_procesos);
    	t_proceso* proceso = buscar_proceso(valor_pid);
	pthread_mutex_unlock(&mutex_procesos);
    if (proceso == NULL) {
        log_error(memory_logger, "Proceso NULL para PID %d", valor_pid);
        return;
    }

    

    if (proceso->path_instrucciones == NULL) {
        log_error(memory_logger, "path_instrucciones es NULL para PID %d", valor_pid);
        return;
    }

	//leer la instruccion del numero "pc" del archivo
	char* instruccion = obtener_instruccion(proceso->path_instrucciones, valor_pc);
	
	log_info(memory_logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s",
             valor_pid, valor_pc, instruccion);

	//mandar la instrucción a la CPU

	t_paquete* paquete =crear_paquete(OBTENER_INSTRUCCION);
	agregar_a_paquete(paquete,instruccion,strlen(instruccion) + 1);
	enviar_paquete(paquete, socket_cliente);
	eliminar_paquete(paquete);

	free(instruccion);

}

void obtener_contexto(int socket_cliente){

	//Tomar los datos de un paquete
	t_list* datos = recibir_paquete(socket_cliente);

	int* pid = list_get(datos,0);

	pthread_mutex_lock(&mutex_procesos);
		t_proceso* proceso = buscar_proceso(*pid);
	pthread_mutex_unlock(&mutex_procesos);
	enviar_contexto(proceso->contexto, socket_cliente);

	log_info(memory_logger, "## PID: %d - Contexto enviado", *pid);
	list_destroy_and_destroy_elements(datos, free);
}

void actualizar_contexto(int socket_cliente){
	t_contextoEjecucion* contexto_nuevo= recibir_contexto(socket_cliente);

	pthread_mutex_lock(&mutex_procesos);
		t_proceso* proceso1 = buscar_proceso(contexto_nuevo->pid);
	pthread_mutex_unlock(&mutex_procesos);
	memcpy(proceso1->contexto,contexto_nuevo,sizeof(t_contextoEjecucion));

	log_info(memory_logger,"## PID: %d - Contexto actualizado", contexto_nuevo->pid);

}

char* obtener_instruccion(char* path, int numero_linea){
	FILE* archivo = fopen(path, "r");
	if (archivo == NULL){
		log_error(memory_logger,"No se pudo abrir el archivo");
		exit(EXIT_FAILURE);
	}

	char* linea = NULL;
	size_t longitud = 0;
	int linea_actual=0;

	while (getline(&linea,&longitud,archivo)!=-1){
		
		if(linea_actual==numero_linea){
			linea[strcspn(linea,"\n")] = '\0';
			fclose(archivo);
			return linea;
		}
		linea_actual++;
	}

	fclose(archivo);
	free(linea);

	return strdup("exit");;
}


t_proceso* buscar_proceso(int pid_buscado){
	
	bool el_proceso(void* elemento){
		t_proceso* proceso = (t_proceso*) elemento;
		return proceso->pid == pid_buscado;
	}

	t_proceso* resultado = list_find(lista_procesos, el_proceso);

	if(resultado==NULL){
		log_error(memory_logger, "NO ENCONTRE PROCESO con PID %d", pid_buscado);
    	return NULL;	
	}

	return resultado;
}

void* atender_scheduler(void* socket){
	int socket_scheduler = *(int *) socket;

	free(socket);

	while(1){
		
		int cod_op = recibir_operacion(socket_scheduler);

		switch (cod_op) {
			case CREAR_PROCESO:{
				
			    t_list* datos = recibir_paquete(socket_scheduler);
			    int* pid =list_get(datos,0);

			    char* path_relativo = list_get(datos,1);
				
			
			    char* path_completo =malloc(strlen(SCRIPTS_BASEPATH)+strlen(path_relativo) + 2);
			    sprintf(path_completo, "%s/%s",SCRIPTS_BASEPATH,path_relativo);
				t_proceso* nuevo_proceso = malloc(sizeof(t_proceso));
			    nuevo_proceso->pid = *pid;
			    nuevo_proceso->path_instrucciones = path_completo;
			    nuevo_proceso->contexto = crear_contexto_vacio(*pid);
				
			    pthread_mutex_lock(&mutex_procesos);
			    	list_add(lista_procesos,nuevo_proceso);
			    pthread_mutex_unlock(&mutex_procesos);

			    log_info(memory_logger,"## PID: %d - Proceso creado", *pid);

				int ok = 1;
    			send(socket_scheduler, &ok, sizeof(int), 0);	

			    list_destroy_and_destroy_elements(datos,free);

				break;
			}

			case SYSCALL_EXIT:{
				t_list* datos = recibir_paquete(socket_scheduler);
				int* pid = list_get(datos, 0);
				int valor_pid = *pid;
				list_destroy_and_destroy_elements(datos, free);

				pthread_mutex_lock(&mutex_procesos);
					t_proceso* proceso = buscar_proceso(valor_pid);
					if (proceso != NULL) {
						bool mismo_pid(void* e) { return ((t_proceso*)e)->pid == valor_pid; }
						list_remove_by_condition(lista_procesos, mismo_pid);
						list_destroy_and_destroy_elements(proceso->contexto->tabla_segmentos, free);
						free(proceso->contexto);
						free(proceso->path_instrucciones);
						free(proceso);
					}
				pthread_mutex_unlock(&mutex_procesos);

				log_info(memory_logger, "## PID: %d - Proceso finalizado", valor_pid);
				break;
			}

			case CREAR_SEGMENTO:
				
				t_list* datos =recibir_paquete(socket_scheduler);

				int* pid = list_get(datos,0);
				int* id_segmento = list_get(datos,1);
				uint32_t* tamanio = list_get(datos, 2);

				//mas jaja, falta crearlo  
				int resultado = crear_segmento(*pid, *id_segmento,*tamanio,socket_scheduler);

				list_destroy_and_destroy_elements(datos,free);

				t_paquete* respuesta =crear_paquete(CREAR_SEGMENTO);
				agregar_a_paquete(respuesta, &resultado, sizeof(int));
				enviar_paquete(respuesta, socket_scheduler);
				eliminar_paquete(respuesta);

				break;
			case ELIMINAR_SEGMENTO:
				break;
				leer_dato();

			case ESCRIBIR_DATO:
				break;
				t_list* datos recibir_paquete(socket_scheduler);

				uint32_t* dir_fisica=list(datos,1);
				void* contenido = list_get(datos,2);
				uint32_t* tamanio = list_get(datos,3);

				escribir_dat(*dir_fisica,*tamanio,contenido);

				list_destroy_and_destroy_elements(datos,free);

			case LEER_DATO:
				break;
			case -1:
				log_error(memory_logger, "el cliente se desconecto. Terminando servidor");
				exit(EXIT_FAILURE);
				break;
			default:
				log_warning(memory_logger, "Operacion desconocida para scheduler");
				break;
		}
	}

	
	liberar_conexion(socket_scheduler); 

}




t_contextoEjecucion* crear_contexto_vacio(int pid_nuevo){
	t_contextoEjecucion* contexto = malloc(sizeof(t_contextoEjecucion));
	contexto->pid=pid_nuevo;
	contexto->PC = 0;
	contexto->registros.AX = 0;
	contexto->registros.BX = 0;
	contexto->registros.CX = 0;
	contexto->registros.DX = 0;
	contexto->registros.EAX = 0;
	contexto->registros.EBX = 0;
	contexto->registros.ECX = 0;
	contexto->registros.EDX = 0;
	contexto->registros.SI = 0;
	contexto->registros.DI = 0;
	contexto->tabla_segmentos = list_create();
	return contexto;
}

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

