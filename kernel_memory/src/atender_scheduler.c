#include "atender_scheduler.h"
#include "atender_swap.h"
#include "atender_cpu.h"

// Libera un t_segmento_swap: devuelve sus bloques al bitmap del SWAP (nivel b: heap + bitmap,
// el .bin no se toca) y libera el array de bloques y la estructura.
static void destruir_segmento_swap(void* elemento){
	t_segmento_swap* s = (t_segmento_swap*) elemento;
	liberar_bloques_swap(s->bloques, s->cant_bloques);
	free(s->bloques);
	free(s);
}

void* atender_scheduler(void* socket){
	int socket_scheduler = *(int *) socket;

	free(socket);

	while(1){
		
		int cod_op = recibir_operacion(socket_scheduler);

		switch (cod_op) {
			case CREAR_PROCESO: {
				
			    t_list* datos = recibir_paquete(socket_scheduler);
			    int* pid =list_get(datos,0);

			    char* path_relativo = list_get(datos,1);

			    char* path_completo =malloc(strlen(SCRIPTS_BASEPATH)+strlen(path_relativo) + 2);
			    sprintf(path_completo, "%s/%s",SCRIPTS_BASEPATH,path_relativo);
				t_proceso* nuevo_proceso = malloc(sizeof(t_proceso));
			    nuevo_proceso->pid = *pid;
			    nuevo_proceso->path_instrucciones = path_completo;
			    nuevo_proceso->contexto = crear_contexto_vacio(*pid);
			    nuevo_proceso->segmentos_suspendidos = list_create();

			    pthread_mutex_lock(&mutex_procesos);
			    	list_add(lista_procesos,nuevo_proceso);
			    pthread_mutex_unlock(&mutex_procesos);

			    log_info(memory_logger,"## PID: %d - Proceso creado", *pid);

			    list_destroy_and_destroy_elements(datos,free);
				
				int ok = 1;

				t_paquete* respuesta = crear_paquete(CREAR_PROCESO);
                agregar_a_paquete(respuesta, &ok, sizeof(int));
                enviar_paquete(respuesta, socket_scheduler);
                eliminar_paquete(respuesta);


				break;
			}
			case SYSCALL_EXIT: {
				t_list* datos = recibir_paquete(socket_scheduler);
				int pid = *(int*) list_get(datos, 0);
				list_destroy_and_destroy_elements(datos, free);

				pthread_mutex_lock(&mutex_procesos);
					t_proceso* proceso = buscar_proceso(pid);
					
					if (proceso != NULL) {
						while (!list_is_empty(proceso->contexto->tabla_segmentos)) {
							t_segmento* seg = list_get(proceso->contexto->tabla_segmentos, 0);
							eliminar_segmento(pid, seg->id_segmento);
						}
						bool mismo_pid(void* e) { return ((t_proceso*)e)->pid == pid; }

						list_remove_by_condition(lista_procesos, mismo_pid);

						list_destroy_and_destroy_elements(proceso->contexto->tabla_segmentos, free);
						free(proceso->contexto);
						list_destroy_and_destroy_elements(proceso->segmentos_suspendidos, destruir_segmento_swap);
						free(proceso->path_instrucciones);
						free(proceso);
					}
				pthread_mutex_unlock(&mutex_procesos);

				log_info(memory_logger, "## PID: %d - Proceso finalizado", pid);
				break;
			}
			case CREAR_SEGMENTO: {
				
				t_list* datos =recibir_paquete(socket_scheduler);

				int* id_segmento = list_get(datos,0);
				uint32_t* tamanio = list_get(datos, 1);
				int* pid = list_get(datos,2);
				
				//mas jaja, falta crearlo  
				int resultado = crear_segmento(*pid, *id_segmento,*tamanio,socket_scheduler);

				list_destroy_and_destroy_elements(datos,free);

				t_paquete* respuesta = crear_paquete(RESPUESTA_CREAR_SEGMENTO);
                agregar_a_paquete(respuesta, &resultado, sizeof(int));
                enviar_paquete(respuesta, socket_scheduler);
                eliminar_paquete(respuesta);

				break;
			}
			case ELIMINAR_SEGMENTO: {
				
				t_list* datos =recibir_paquete(socket_scheduler);
				
				int* id_seg = list_get(datos,0);
				int* pid = list_get(datos,1);
				


				eliminar_segmento(*pid,*id_seg);

				list_destroy_and_destroy_elements(datos, free);
				
				
				int ok = 1; 
                t_paquete* respuesta = crear_paquete(RESPUESTA_ELIMINAR_SEGMENTO);
                agregar_a_paquete(respuesta, &ok, sizeof(int));
                enviar_paquete(respuesta, socket_scheduler);
                eliminar_paquete(respuesta);

				break;
			}
			case ESCRIBIR_DATO:{
				t_list* datos = recibir_paquete(socket_scheduler);

				int* pid_w = list_get(datos,0);
				uint32_t* dir_logica = list_get(datos,1);
				void* contenido = list_get(datos,2);
				uint32_t* tamanio = list_get(datos,3);

				// Si el proceso está suspendido su memoria vive en el SWAP: escribimos
				// ahí en vez de intentar traducir contra la tabla de segmentos (vacía).
				
				
				pthread_mutex_lock(&mutex_procesos);
				t_proceso* proceso_w = buscar_proceso(*pid_w);
				bool validar;
				if(proceso_w != NULL && !list_is_empty(proceso_w->segmentos_suspendidos)){
					validar = escribir_dato_suspendido(proceso_w, *dir_logica, *tamanio, contenido);
				} else {
					uint32_t dir_fisica_w;
					bool ok_trad = traducir_direccion_km(*pid_w, *dir_logica, *tamanio, &dir_fisica_w);
					validar = ok_trad && escribir_dato(dir_fisica_w,*tamanio,contenido);

					if(ok_trad){
        				log_info(memory_logger, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d",*pid_w, dir_fisica_w, *tamanio);					
					}		
				}
				pthread_mutex_unlock(&mutex_procesos);

				// Siempre respondemos para no dejar colgado al scheduler (sem_respuesta_km),
				// incluso ante SEG_FAULT.
				(void) validar;

				t_paquete* respuesta =crear_paquete(MEMORIA_ESCRITA);
				enviar_paquete(respuesta,socket_scheduler);
				eliminar_paquete(respuesta);

				list_destroy_and_destroy_elements(datos,free);
				break;
			}
			case LEER_DATO: {
				t_list* datos = recibir_paquete(socket_scheduler);
				int* pid_r = list_get(datos,0);
				uint32_t* dir_logica = list_get(datos,1);
				uint32_t* tamanio = list_get(datos,2);

				void* contenido = calloc(1, *tamanio);

				// Si el proceso está suspendido leemos su copia en el SWAP.
				pthread_mutex_lock(&mutex_procesos);
				t_proceso* proceso_r = buscar_proceso(*pid_r);
				bool validar;
				if(proceso_r != NULL && !list_is_empty(proceso_r->segmentos_suspendidos)){
					validar = leer_dato_suspendido(proceso_r, *dir_logica, *tamanio, contenido);
				} else {
					uint32_t dir_fisica_r;
					bool ok_trad = traducir_direccion_km(*pid_r, *dir_logica, *tamanio, &dir_fisica_r);
					validar = ok_trad && leer_dato(dir_fisica_r,*tamanio,contenido);
				    
					if (ok_trad) {   // <-- agregar
        				log_info(memory_logger, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d",*pid_r, dir_fisica_r, *tamanio);
					
					}
				
				}
				pthread_mutex_unlock(&mutex_procesos);

				// Siempre respondemos (ante SEG_FAULT devolvemos el buffer en cero) para
				// no dejar colgado al scheduler.
				(void) validar;
				t_paquete* paquete_respuesta = crear_paquete(MEMORIA_LEIDA);
				agregar_a_paquete(paquete_respuesta, contenido, *tamanio);
				enviar_paquete(paquete_respuesta, socket_scheduler);
				eliminar_paquete(paquete_respuesta);

				free(contenido);

				list_destroy_and_destroy_elements(datos,free);
				break;
			}
			case MEMORIA_DISPONIBLE: {
				t_list* datos = recibir_paquete(socket_scheduler);
				int* pid = list_get(datos, 0);
				int valor_pid = *pid;
				list_destroy_and_destroy_elements(datos, free);

				// ¿Entran todos los segmentos suspendidos del proceso sin compactar?
				int cabe = proceso_entra_sin_compactar(valor_pid) ? 1 : 0;
				t_paquete* respuesta = crear_paquete(MEMORIA_DISPONIBLE);
				agregar_a_paquete(respuesta, &cabe, sizeof(int));
				enviar_paquete(respuesta, socket_scheduler);
				eliminar_paquete(respuesta);

				break;
			}
			case SUSPENDER_PROCESO: {
				t_list* datos = recibir_paquete(socket_scheduler);
				int pid = *(int*) list_get(datos, 0);
				list_destroy_and_destroy_elements(datos, free);

				int res = suspender_proceso(pid);

				t_paquete* respuesta = crear_paquete(RESPUESTA_SUSPENDER);
				agregar_a_paquete(respuesta, &res, sizeof(int));
				enviar_paquete(respuesta, socket_scheduler);
				eliminar_paquete(respuesta);

				break;
			}
			case DESUSPENDER_PROCESO: {
				t_list* datos = recibir_paquete(socket_scheduler);
				int pid = *(int*) list_get(datos, 0);
				list_destroy_and_destroy_elements(datos, free);

				int res = desuspender_proceso(pid);

				t_paquete* respuesta = crear_paquete(RESPUESTA_DESUSPENDER);
				agregar_a_paquete(respuesta, &res, sizeof(int));
				enviar_paquete(respuesta, socket_scheduler);
				eliminar_paquete(respuesta);
				break;
			}
			case SOLICITAR_COMPACTACION:{
				t_list* basura = recibir_paquete(socket_scheduler);
    			list_destroy_and_destroy_elements(basura, free);
				compactar();
				
				usleep(COMPACTION_DELAY*1000);
				log_info(memory_logger,"LE GANAMOS A EGIPTO ESTA LOCURAAAAAAAAA");
				t_paquete* paquete_respuesta = crear_paquete(COMPACTACION_FINALIZADA);
				int ok = 1; 
   				agregar_a_paquete(paquete_respuesta, &ok, sizeof(int));
				enviar_paquete(paquete_respuesta,socket_scheduler);
				eliminar_paquete(paquete_respuesta);

				break;
			}
			case -1:

				
				log_error(memory_logger, "el cliente se desconecto. Terminando servidor");
				exit(EXIT_FAILURE);


				break;
			default:
                log_warning(memory_logger, "Operación desconocida recibida de SCHEDULER: %d", cod_op);
                break;
		}
	}

	
	liberar_conexion(socket_scheduler); 

}

/*Creación de segmento
	crear un segmento de kernel memory, recibe el PID del proceso, un ID de segmento y 
	el tamaño que debe tener el nuevo segmento
	... tiene muchos matices

*/

int crear_segmento(int pid, int id_segmento, uint32_t tamanio,int socket_scheduler){

	if(tamanio > (uint32_t)SEGMENT_MAX_SIZE){
		log_error(memory_logger,"PID: %d - No se pudo crear el segmento %d - Tamaño solicitado: %d excede el máximo permitido: %d", pid, id_segmento, tamanio, SEGMENT_MAX_SIZE);
		return -1;
	}

	t_hueco_libre* huecoLibre = seleccionar_hueco(tamanio);

	uint32_t memoria_libre = tamanio_memoria_libre();

	//Es cuando surge la compactación

	if (huecoLibre == NULL) {
        if(memoria_libre >= tamanio) {
            log_warning(memory_logger, "## Sin espacio contiguo, solicitar compactacion");
            return 2; // 2 significa COMPACTAR
        } else {
            log_info(memory_logger, "Out Of Memory absoluto");
            return 0; // 0 significa ERROR/OOM
        }
    }

	t_segmento* segmento = malloc(sizeof(t_segmento));
	segmento->id_segmento = id_segmento;
	segmento->base = huecoLibre->base;
	segmento->limite = huecoLibre->base + tamanio;
	//Es posible que tenga que modificar el limite o tamanio si 
	//no se logra entender bien donde se guardan las cosas

	//ocupar el hueco elegido (lo achica o lo elimina si queda vacío)
	ocupar_hueco(huecoLibre, tamanio);

	t_proceso* proceso = buscar_proceso(pid);

	//se mando el segmento a la tabla de procesos
	list_add(proceso->contexto->tabla_segmentos,segmento);

	log_info(memory_logger, "## PID: %d - Segmento Creado %d - Tamaño: %d",proceso->pid,segmento->id_segmento,tamanio);


	return 1;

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

/*Eliminacion de segmento
	Se recibe como paraemtro el PiD y el ID del segmento a eliminar
	Se eliminar dicha entrada en la tabla de segmentos del proceso
	Se marca como espacio libre en la memoria
*/

void eliminar_segmento(int pid, int id_segmento){

	t_proceso* proceso = buscar_proceso(pid);
	
	bool mismo_seg(void* elemento){
		return ((t_segmento*)elemento)->id_segmento == id_segmento;
	};

	t_segmento* seg = list_remove_by_condition(proceso->contexto->tabla_segmentos, mismo_seg);

	if (seg == NULL) return;

	//marca el espacio del segmento como hueco libre (fusionando con adyacentes)
	marcar_hueco_libre(seg->base, seg->limite - seg->base);

	free(seg);

}

/* Ocupa 'tamanio' bytes del hueco: lo achica, o lo elimina de la lista si el
   segmento lo llena por completo. */
void ocupar_hueco(t_hueco_libre* hueco, uint32_t tamanio){
	
	if(hueco->tamanio == tamanio){
		bool ese_hueco(void* elemento){
			return elemento == hueco;
		}
		list_remove_and_destroy_by_condition(lista_huecos_libres, ese_hueco, free);
	}else{
		hueco->base += tamanio;
		hueco->tamanio -= tamanio;
	}
}

/* Marca [base, base+tamanio) como hueco libre, fusionando con los huecos
   adyacentes (izquierda y/o derecha) si los hubiera. */
void marcar_hueco_libre(uint32_t base, uint32_t tamanio){
	t_hueco_libre* hueco_libre = malloc(sizeof(t_hueco_libre));
	hueco_libre->base = base;
	hueco_libre->tamanio = tamanio;

	t_hueco_libre* hueco_izq = NULL;
	for(int i=0; i<list_size(lista_huecos_libres); i++){
		t_hueco_libre* hueco = list_get(lista_huecos_libres, i);
		if(hueco->base + hueco->tamanio == hueco_libre->base){
			hueco_izq = hueco;
			break;
		}
	}

	t_hueco_libre* hueco_der = NULL;
	for(int i=0; i<list_size(lista_huecos_libres); i++){
		t_hueco_libre* hueco = list_get(lista_huecos_libres, i);
		if(hueco_libre->base + hueco_libre->tamanio == hueco->base){
			hueco_der = hueco;
			break;
		}
	}

	if(hueco_izq != NULL && hueco_der != NULL){
		hueco_izq->tamanio += (hueco_libre->tamanio + hueco_der->tamanio);
		bool mismo_der(void* elemento){ return elemento == hueco_der; }
		list_remove_and_destroy_by_condition(lista_huecos_libres, mismo_der, free);
		free(hueco_libre);
	}else if(hueco_izq != NULL){
		hueco_izq->tamanio += hueco_libre->tamanio;
		free(hueco_libre);
	}else if(hueco_der != NULL){
		hueco_der->base = hueco_libre->base;
		hueco_der->tamanio += hueco_libre->tamanio;
		free(hueco_libre);
	}else{
		list_add(lista_huecos_libres, hueco_libre);
	}
}

t_stick_km* buscar_stick(uint32_t dir_fisica){

	pthread_mutex_lock(&mutex_lista_ms);
	for(int i=0; i<list_size(lista_memory_stick);i++){

		t_stick_km* stick=list_get(lista_memory_stick,i);

		if(dir_fisica>= stick->info->offset_base && dir_fisica < stick->info->offset_base + stick->info->tamanio){
			pthread_mutex_unlock(&mutex_lista_ms);
			return stick;
		}

	}
	pthread_mutex_unlock(&mutex_lista_ms);

	return NULL;

}

//Funcion para calcular tamanio de huecos libres

uint32_t tamanio_memoria_libre() {

	uint32_t tamanioLibre =0;
	//Creo que faltaria un mutex

	for(int i=0;i < list_size(lista_huecos_libres);i++){
		
		t_hueco_libre* hueco = list_get(lista_huecos_libres,i);

		tamanioLibre += hueco->tamanio;
	}

	return tamanioLibre;
}

t_hueco_libre* seleccionar_hueco(uint32_t tamanio){

	t_hueco_libre* elegido = NULL;

	bool es_best = strcmp(ALLOCATION_STRATEGY, "BEST") ==0;

	pthread_mutex_lock(&mutex_huecos_libres);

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

	pthread_mutex_unlock(&mutex_huecos_libres);

	return elegido;
}

/*lectura de datos
	Va a estar asociada a un pedido directo de scheduler
	va a oficar de intermedario entre la IO de tipo STDOUT y el Memory
	pidiendole los bytes determinados que se encuentra almacenada en uno o varios memory stick

	se recibe como parametros
	*direccion fisica y tamaño a leer

	Se necesita una traducción de la dirección logica a fisica 


*/

/* Traduce una dirección lógica del proceso a física usando su tabla de
   segmentos (autoritativa y ya actualizada por la compactación). Replica la
   MMU de la CPU. Devuelve false ante SEG_FAULT (segmento inexistente o fuera
   de límite). */
bool traducir_direccion_km(int pid, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica){

	t_proceso* proceso = buscar_proceso(pid);

	if(proceso == NULL){
		log_error(memory_logger, "Traducción: PID %d inexistente", pid);
		return false;
	}

	uint32_t num_segmento = dir_logica / (uint32_t)SEGMENT_MAX_SIZE;
	uint32_t offset = dir_logica % (uint32_t)SEGMENT_MAX_SIZE;

	t_list* tabla = proceso->contexto->tabla_segmentos;
	t_segmento* segmento = NULL;
	for(int i = 0; i < list_size(tabla); i++){
		t_segmento* s = list_get(tabla, i);
		if(s->id_segmento == (int)num_segmento){
			segmento = s;
			break;
		}
	}

	if(segmento == NULL){
		log_error(memory_logger, "PID: %d - SEG_FAULT - Segmento inexistente: %u", pid, num_segmento);
		return false;
	}

	uint32_t tamanio_real_segmento = segmento->limite - segmento->base;
	if(offset + tamanio > tamanio_real_segmento){
		log_error(memory_logger, "PID: %d - SEG_FAULT - Offset: %u - Tamaño: %u - Límite segmento: %u",
			pid, offset, tamanio, tamanio_real_segmento);
		return false;
	}

	*dir_fisica = segmento->base + offset;
	return true;
}

bool leer_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido){

	uint32_t leido =0;

	while(leido < tamanio){

		t_stick_km* stick =buscar_stick(dir_fisica + leido);

		if (stick == NULL){
			return false;
		}

		uint32_t disponible_stick = (stick->info->offset_base + stick->info->tamanio) - (dir_fisica + leido);

		uint32_t leer = (tamanio-leido) < disponible_stick ? (tamanio-leido) : disponible_stick;

		// round-trip serializado por stick: envío el pedido y espero a que el hilo
		// lector (atender_memory_stick) reciba la respuesta y me despierte.
		pthread_mutex_lock(&stick->mutex);

		t_paquete* paquete = crear_paquete(KERNEL_LEER_MEMORIA);
		uint32_t dir_mandar = dir_fisica + leido;
		agregar_a_paquete(paquete, &dir_mandar, sizeof(uint32_t));
		agregar_a_paquete(paquete,&leer, sizeof(uint32_t));
		enviar_paquete(paquete, stick->info->socket);
		eliminar_paquete(paquete);

		sem_wait(&stick->sem_respuesta);

		if(!stick->conectado){
			pthread_mutex_unlock(&stick->mutex);
			return false;
		}

		void* byte_leidos = list_get(stick->respuesta,0);
		memcpy((char*)contenido + leido, byte_leidos,leer);
		//memcpy (destino, origen, cantidad de bytes);
		list_destroy_and_destroy_elements(stick->respuesta,free);
		stick->respuesta = NULL;

		pthread_mutex_unlock(&stick->mutex);

		leido += leer;

	}

	return true;
}

/*Escritura de datos

	va a estar asociada a un pedido directo kernel scheduler
	que comienza la IO de tipo STDIN

	pidiendole que escriba una serie de bytes en uno o varios memory stick

	recibe una direccion fisica y una cantidad de bytes a escribir

	se necesita la traducción de la dirección logica a fisica 

*/

bool escribir_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido){

	uint32_t escrito =0;

	while(escrito < tamanio){

		t_stick_km* stick = buscar_stick(dir_fisica+escrito);

        if (stick == NULL){
            return false;
        }

		uint32_t disponible_stick = (stick->info->offset_base + stick->info->tamanio) - (dir_fisica + escrito);

		uint32_t escribir = (tamanio-escrito) < disponible_stick ? (tamanio-escrito) : disponible_stick;

		// round-trip serializado por stick: el hilo lector me despierta al llegar MEMORIA_ESCRITA
		pthread_mutex_lock(&stick->mutex);

		t_paquete* paquete = crear_paquete(KERNEL_ESCRIBIR_MEMORIA);
		uint32_t dir_mandar = dir_fisica + escrito;

		agregar_a_paquete(paquete,&dir_mandar, sizeof(uint32_t));
		agregar_a_paquete(paquete, (char*)contenido + escrito,escribir);
		agregar_a_paquete(paquete, &escribir,sizeof(uint32_t));

		enviar_paquete(paquete, stick->info->socket);
		eliminar_paquete(paquete);

		sem_wait(&stick->sem_respuesta);

		if(!stick->conectado){
			pthread_mutex_unlock(&stick->mutex);
			return false;
		}

		pthread_mutex_unlock(&stick->mutex);

		escrito+=escribir;

	}

	return true;

}

/* Busca en los segmentos suspendidos (en SWAP) del proceso el t_segmento_swap
   correspondiente a la dirección lógica y valida límites. Debe llamarse con
   mutex_procesos tomado. Devuelve NULL ante SEG_FAULT. */
static t_segmento_swap* resolver_segmento_swap(t_proceso* proceso, uint32_t dir_logica, uint32_t tamanio, uint32_t* offset_out){
	uint32_t num_segmento = dir_logica / (uint32_t)SEGMENT_MAX_SIZE;
	uint32_t offset = dir_logica % (uint32_t)SEGMENT_MAX_SIZE;

	t_segmento_swap* seg = NULL;
	for(int i = 0; i < list_size(proceso->segmentos_suspendidos); i++){
		t_segmento_swap* s = list_get(proceso->segmentos_suspendidos, i);
		if(s->id_segmento == (int)num_segmento){
			seg = s;
			break;
		}
	}

	if(seg == NULL){
		log_error(memory_logger, "PID: %d - SEG_FAULT - Segmento inexistente: %u", proceso->pid, num_segmento);
		return NULL;
	}

	if(offset + tamanio > seg->tamanio){
		log_error(memory_logger, "PID: %d - SEG_FAULT - Offset: %u - Tamaño: %u - Límite segmento: %u",
			proceso->pid, offset, tamanio, seg->tamanio);
		return NULL;
	}

	*offset_out = offset;
	return seg;
}

/* Escribe `tamanio` bytes en la copia en SWAP de un proceso suspendido (read-modify-write
   bloque a bloque). Debe llamarse con mutex_procesos tomado. */
bool escribir_dato_suspendido(t_proceso* proceso, uint32_t dir_logica, uint32_t tamanio, void* contenido){
	uint32_t offset;
	t_segmento_swap* seg = resolver_segmento_swap(proceso, dir_logica, tamanio, &offset);
	if(seg == NULL){
		return false;
	}

	uint32_t escrito = 0;
	while(escrito < tamanio){
		uint32_t pos = offset + escrito;
		int idx = pos / swap_block_size;
		uint32_t off_bloque = pos % swap_block_size;
		uint32_t restante_bloque = swap_block_size - off_bloque;
		uint32_t en_bloque = (tamanio - escrito) < restante_bloque ? (tamanio - escrito) : restante_bloque;

		void* bloque = leer_bloque_swap(seg->bloques[idx]);
		if(bloque == NULL){
			return false;
		}
		memcpy((char*)bloque + off_bloque, (char*)contenido + escrito, en_bloque);
		escribir_bloque_swap(seg->bloques[idx], bloque);
		free(bloque);

		escrito += en_bloque;
	}

	return true;
}

/* Lee `tamanio` bytes desde la copia en SWAP de un proceso suspendido hacia `contenido`.
   Debe llamarse con mutex_procesos tomado. */
bool leer_dato_suspendido(t_proceso* proceso, uint32_t dir_logica, uint32_t tamanio, void* contenido){
	uint32_t offset;
	t_segmento_swap* seg = resolver_segmento_swap(proceso, dir_logica, tamanio, &offset);
	if(seg == NULL){
		return false;
	}

	uint32_t leido = 0;
	while(leido < tamanio){
		uint32_t pos = offset + leido;
		int idx = pos / swap_block_size;
		uint32_t off_bloque = pos % swap_block_size;
		uint32_t restante_bloque = swap_block_size - off_bloque;
		uint32_t en_bloque = (tamanio - leido) < restante_bloque ? (tamanio - leido) : restante_bloque;

		void* bloque = leer_bloque_swap(seg->bloques[idx]);
		if(bloque == NULL){
			return false;
		}
		memcpy((char*)contenido + leido, (char*)bloque + off_bloque, en_bloque);
		free(bloque);

		leido += en_bloque;
	}

	return true;
}

/*Compactación
*/

bool comparar_por_base(void* segmento1, void* segmento2){
	return ((t_segmento*)segmento1)->base < ((t_segmento*)segmento2)->base;
}

t_list* ordenar_tabla_segmentos(){

	t_list* todos_los_segmentos = list_create();

	for(int i=0; i< list_size(lista_procesos); i++){
		t_proceso* proceso = list_get(lista_procesos,i);

		t_list* tabla = proceso->contexto->tabla_segmentos;

		for(int j =0; j< list_size(tabla); j++){
			list_add(todos_los_segmentos,list_get(tabla,j));
		}

	}

	list_sort(todos_los_segmentos,comparar_por_base);

	return todos_los_segmentos;

}

void compactar(){
	
	t_list* segmentos = ordenar_tabla_segmentos();

	uint32_t acumulador = 0;

	for(int i = 0; i < list_size(segmentos);i++){

		t_segmento* segmento = list_get(segmentos, i);
		uint32_t tamanio_segmento = segmento->limite - segmento->base;

		if(segmento->base != acumulador){
			mover_segmento(segmento,acumulador,tamanio_segmento);
			
		}

		acumulador += tamanio_segmento;
	}

	//Toca calcular el nuevo hueco libre

	uint32_t tamanio_memoria_total = tamanio_memoria_libre();


	list_destroy_and_destroy_elements(lista_huecos_libres,free);

	lista_huecos_libres = list_create();


	if(tamanio_memoria_total > 0){
		t_hueco_libre* hueco_libre = malloc(sizeof(t_hueco_libre));

		hueco_libre->base = acumulador;
		hueco_libre->tamanio = tamanio_memoria_total;
		hueco_libre->id_stick = list_size(lista_huecos_libres);
		list_add (lista_huecos_libres,hueco_libre);

	}

	// los t_segmento* son compartidos/propiedad de las tablas por proceso: solo destruir el contenedor
	list_destroy(segmentos);

}

void mover_segmento(t_segmento* segmento, uint32_t nueva_base, uint32_t tamanio_segmento){

	void* contenido = malloc(tamanio_segmento);

	//leer datos
	leer_dato(segmento->base, tamanio_segmento,contenido);

	//modificar datos
	escribir_dato(nueva_base, tamanio_segmento,contenido);

	segmento->base = nueva_base;
	segmento->limite = nueva_base + tamanio_segmento;

	free(contenido);

}

/* cantidad de bloques de SWAP necesarios para 'tamanio' bytes */
static int bloques_para(uint32_t tamanio){
	return (tamanio + swap_block_size - 1) / swap_block_size;
}

/* Suspensión: mueve todos los segmentos del proceso desde los Memory Sticks a
   bloques del SWAP (de a 1 segmento, liberando la memoria tras copiar cada uno).
   Los bloques se asignan por segmento (exclusivos). Devuelve 1 ok, 0 error. */
int suspender_proceso(int pid){
	pthread_mutex_lock(&mutex_procesos);

	t_proceso* proceso = buscar_proceso(pid);
	if(proceso == NULL){
		pthread_mutex_unlock(&mutex_procesos);
		log_error(memory_logger, "Suspensión: PID %d inexistente", pid);
		return 0;
	}

	t_list* tabla = proceso->contexto->tabla_segmentos;

	while(!list_is_empty(tabla)){
		t_segmento* seg = list_get(tabla, 0);
		uint32_t tamanio = seg->limite - seg->base;
		int n = bloques_para(tamanio);

		int* bloques = asignar_bloques_swap(n);
		if(bloques == NULL){
			pthread_mutex_unlock(&mutex_procesos);
			log_error(memory_logger, "Suspensión PID %d: SWAP sin bloques libres", pid);
			return 0;
		}

		//leo el contenido del segmento desde los Memory Sticks (padding a cero)
		void* buffer = calloc(n, swap_block_size);
		leer_dato(seg->base, tamanio, buffer);

		//escribo bloque a bloque en el SWAP
		for(int i = 0; i < n; i++){
			escribir_bloque_swap(bloques[i], (char*)buffer + i * swap_block_size);
		}
		free(buffer);

		//registro dónde quedó el segmento
		t_segmento_swap* seg_swap = malloc(sizeof(t_segmento_swap));
		seg_swap->id_segmento = seg->id_segmento;
		seg_swap->tamanio = tamanio;
		seg_swap->bloques = bloques;
		seg_swap->cant_bloques = n;
		list_add(proceso->segmentos_suspendidos, seg_swap);

		//libero la memoria del segmento y lo saco de la tabla
		marcar_hueco_libre(seg->base, tamanio);
		list_remove(tabla, 0);
		free(seg);
	}

	pthread_mutex_unlock(&mutex_procesos);
	log_info(memory_logger, "## PID: %d - Proceso Suspendido", pid);
	return 1;
}

/* Des-suspensión: restaura los segmentos del proceso desde el SWAP a la memoria
   principal usando el algoritmo de huecos, regenerando la tabla de segmentos.
   Devuelve 1 ok, 0 si algún segmento no entra (no debería: el scheduler valida
   antes con MEMORIA_DISPONIBLE). */
int desuspender_proceso(int pid){
	pthread_mutex_lock(&mutex_procesos);

	t_proceso* proceso = buscar_proceso(pid);
	if(proceso == NULL){
		pthread_mutex_unlock(&mutex_procesos);
		log_error(memory_logger, "Des-suspensión: PID %d inexistente", pid);
		return 0;
	}

	t_list* suspendidos = proceso->segmentos_suspendidos;

	while(!list_is_empty(suspendidos)){
		t_segmento_swap* seg_swap = list_get(suspendidos, 0);
		uint32_t tamanio = seg_swap->tamanio;

		t_hueco_libre* hueco = seleccionar_hueco(tamanio);
		if(hueco == NULL){
			pthread_mutex_unlock(&mutex_procesos);
			log_error(memory_logger, "Des-suspensión PID %d: sin hueco para segmento %d", pid, seg_swap->id_segmento);
			return 0;
		}

		uint32_t nueva_base = hueco->base;
		ocupar_hueco(hueco, tamanio);

		//leo los bloques del SWAP y escribo el contenido en los Memory Sticks
		void* buffer = calloc(seg_swap->cant_bloques, swap_block_size);
		for(int i = 0; i < seg_swap->cant_bloques; i++){
			void* bloque = leer_bloque_swap(seg_swap->bloques[i]);
			memcpy((char*)buffer + i * swap_block_size, bloque, swap_block_size);
			free(bloque);
		}
		escribir_dato(nueva_base, tamanio, buffer);
		free(buffer);

		//regenero la entrada en la tabla de segmentos
		t_segmento* seg = malloc(sizeof(t_segmento));
		seg->id_segmento = seg_swap->id_segmento;
		seg->base = nueva_base;
		seg->limite = nueva_base + tamanio;
		list_add(proceso->contexto->tabla_segmentos, seg);

		//libero los bloques de SWAP y la estructura de suspensión
		liberar_bloques_swap(seg_swap->bloques, seg_swap->cant_bloques);
		free(seg_swap->bloques);
		list_remove(suspendidos, 0);
		free(seg_swap);
	}

	pthread_mutex_unlock(&mutex_procesos);
	log_info(memory_logger, "## PID: %d - Proceso Des-suspendido", pid);
	return 1;
}

/* Simula ubicar todos los segmentos suspendidos del proceso en copias de los
   huecos actuales usando el algoritmo (BEST/WORST). Devuelve true si todos
   entran sin necesidad de compactar. */
bool proceso_entra_sin_compactar(int pid){
	t_proceso* proceso = buscar_proceso(pid);
	if(proceso == NULL) return false;

	//copio la lista de huecos para no mutar la real
	t_list* copia_huecos = list_create();
	for(int i = 0; i < list_size(lista_huecos_libres); i++){
		t_hueco_libre* h = list_get(lista_huecos_libres, i);
		t_hueco_libre* c = malloc(sizeof(t_hueco_libre));
		c->base = h->base;
		c->tamanio = h->tamanio;
		c->id_stick = h->id_stick;
		list_add(copia_huecos, c);
	}

	bool es_best = strcmp(ALLOCATION_STRATEGY, "BEST") == 0;
	bool entra = true;

	for(int i = 0; i < list_size(proceso->segmentos_suspendidos); i++){
		t_segmento_swap* seg = list_get(proceso->segmentos_suspendidos, i);

		//busco hueco candidato en la copia (mismo criterio que seleccionar_hueco)
		t_hueco_libre* elegido = NULL;
		for(int j = 0; j < list_size(copia_huecos); j++){
			t_hueco_libre* h = list_get(copia_huecos, j);
			if(h->tamanio < seg->tamanio) continue;
			if(elegido == NULL){ elegido = h; continue; }
			if(es_best && h->tamanio < elegido->tamanio) elegido = h;
			if(!es_best && h->tamanio > elegido->tamanio) elegido = h;
		}

		if(elegido == NULL){ entra = false; break; }

		//ocupo el hueco en la copia
		elegido->tamanio -= seg->tamanio;
		elegido->base += seg->tamanio;
	}

	list_destroy_and_destroy_elements(copia_huecos, free);
	return entra;
}