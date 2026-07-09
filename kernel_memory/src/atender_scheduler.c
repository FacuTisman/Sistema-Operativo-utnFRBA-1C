#include "atender_scheduler.h"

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
				
			    pthread_mutex_lock(&mutex_procesos);
			    	list_add(lista_procesos,nuevo_proceso);
			    pthread_mutex_unlock(&mutex_procesos);

			    log_info(memory_logger,"## PID: %d - Proceso creado", *pid);	
				
				int ok = 1;

				t_paquete* respuesta = crear_paquete(CREAR_PROCESO);
                agregar_a_paquete(respuesta, &ok, sizeof(int));
                enviar_paquete(respuesta, socket_scheduler);
                eliminar_paquete(respuesta);

				break;
			}
			case SYSCALL_EXIT: {
				t_list* datos = recibir_paquete(socket_scheduler);
				int* pid = list_get(datos, 0);
				int valor_pid = *pid;
				list_destroy_and_destroy_elements(datos, free);

				pthread_mutex_lock(&mutex_procesos);
					t_proceso* proceso = buscar_proceso(valor_pid);
					if (proceso != NULL) {
						while (!list_is_empty(proceso->contexto->tabla_segmentos)) {
							int i=0;
							t_segmento* seg = list_get(proceso->contexto->tabla_segmentos, i);							
							eliminar_segmento(valor_pid, seg->id_segmento); 
							i++;
						}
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

				uint32_t dir_fisica_w;
				bool ok_trad = traducir_direccion_km(*pid_w, *dir_logica, *tamanio, &dir_fisica_w);

				bool validar = ok_trad && escribir_dato(dir_fisica_w,*tamanio,contenido);

				if(!validar){
					list_destroy_and_destroy_elements(datos,free);
					break;
				}

				log_info(memory_logger,"..");

				t_paquete* respuesta =crear_paquete(MEMORIA_ESCRITA);
				//faltaria enviarle datos ??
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

				void* contenido = malloc(*tamanio);

				uint32_t dir_fisica_r;
				bool ok_trad = traducir_direccion_km(*pid_r, *dir_logica, *tamanio, &dir_fisica_r);

				bool validar = ok_trad && leer_dato(dir_fisica_r,*tamanio,contenido);

				if(!validar){
					free(contenido);
					list_destroy_and_destroy_elements(datos,free);
					break;
				}

				//capaz esto lo ponga en el switch 
				log_info(memory_logger, "PID");

				//Esto lo toma el scheduler (falta esto )
				t_paquete* paquete_respuesta = crear_paquete(MEMORIA_LEIDA);
				agregar_a_paquete(paquete_respuesta, contenido, *tamanio);
				enviar_paquete(paquete_respuesta, socket_scheduler); //tengo que cambiar a socket_scheduler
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

				// Verificar si los segmentos del proceso caben en memoria disponible
				// sin disparar compactación. Por ahora podés devolver 1 si hay espacio.
				//int cabe = (tamanioMemoriaLibre() > 0) ? 1 : 0;
				int cabe = 1;
				t_paquete* respuesta = crear_paquete(MEMORIA_DISPONIBLE);
				agregar_a_paquete(respuesta, &cabe, sizeof(int));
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
		log_error(memory_logger,"...");

		return -1;
	}

	t_hueco_libre* huecoLibre = seleccionar_hueco(tamanio);

	uint32_t memoria_libre = tamanioMemoriaLibre();

	//Es cuando surge la compactación

	if (huecoLibre == NULL) {
        if(memoria_libre >= tamanio) {
            log_info(memory_logger, "Sin espacio contiguo, solicitar compactacion");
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

		
		list_remove_and_destroy_by_condition(lista_huecos_libres,mismo_der,free);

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

t_memory_stick* buscar_stick(uint32_t dir_fisica){

	for(int i=0; i<list_size(lista_memory_stick);i++){
	
		t_memory_stick* stick=list_get(lista_memory_stick,i);

		if(dir_fisica>= stick->offset_base && dir_fisica < stick->offset_base + stick->tamanio){
			return stick;
		}

	}

	return NULL;

}

//Funcion para calcular tamanio de huecos libres

uint32_t tamanioMemoriaLibre() {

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

		t_memory_stick* stick =buscar_stick(dir_fisica + leido);

		if (stick == NULL){
			return false;
		}

		uint32_t disponible_stick = (stick->offset_base + stick->tamanio) - (dir_fisica + leido);

		uint32_t leer = (tamanio-leido) < disponible_stick ? (tamanio-leido) : disponible_stick;

		//llevar eso a memory stick
		t_paquete* paquete = crear_paquete(KERNEL_LEER_MEMORIA);
		uint32_t dir_mandar = dir_fisica + leido;
		agregar_a_paquete(paquete, &dir_mandar, sizeof(uint32_t));
		agregar_a_paquete(paquete,&leer, sizeof(uint32_t));
		enviar_paquete(paquete, stick->socket); //luego veo esto, esta bien el socket o puerto ?
		eliminar_paquete(paquete);
		
		//aca viene stick
		int op_code = recibir_operacion(stick->socket);
        if(op_code != MEMORIA_LEIDA) {
            log_error(memory_logger, "Se esperaba MEMORIA_LEIDA, llegó: %d", op_code);
        }
		t_list* respuesta = recibir_paquete(stick->socket);
		void* byte_leidos = list_get(respuesta,0);
		memcpy((char*)contenido + leido, byte_leidos,leer);
		//memcpy (destino, origne, cantidad de bytes);
		list_destroy_and_destroy_elements(respuesta,free);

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

		t_memory_stick* stick = buscar_stick(dir_fisica+escrito);

        if (stick == NULL){
            return false;
        }

		uint32_t disponible_stick = (stick->offset_base + stick->tamanio) - (dir_fisica + escrito);

		uint32_t escribir = (tamanio-escrito) < disponible_stick ? (tamanio-escrito) : disponible_stick;

		//pa stick
		t_paquete* paquete = crear_paquete(KERNEL_ESCRIBIR_MEMORIA);
		uint32_t dir_mandar = dir_fisica + escrito;

		agregar_a_paquete(paquete,&dir_mandar, sizeof(uint32_t));
		agregar_a_paquete(paquete, (char*)contenido + escrito,escribir);
		agregar_a_paquete(paquete, &escribir,sizeof(uint32_t));

		enviar_paquete(paquete, stick->socket);
		eliminar_paquete(paquete);

		int op_code = recibir_operacion(stick->socket);
        if(op_code != MEMORIA_ESCRITA) {
            log_error(memory_logger, "Se esperaba MEMORIA_ESCRITA, llegó: %d", op_code);
        }
		//vendria algo de stick ?
		t_list* respuesta=recibir_paquete(stick->socket);
		list_destroy_and_destroy_elements(respuesta, free);
		//luego agrego lo que faltaría

		escrito+=escribir;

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

	uint32_t tamanio_memoria_total = tamanioMemoriaLibre();


	list_destroy_and_destroy_elements(lista_huecos_libres,free);

	lista_huecos_libres = list_create();


	if(tamanio_memoria_total > 0){
		t_hueco_libre* hueco_libre = malloc(sizeof(t_hueco_libre));

		hueco_libre->base = acumulador;
		hueco_libre->tamanio = tamanio_memoria_total;
		hueco_libre->id_stick = list_size(lista_huecos_libres);
		list_add (lista_huecos_libres,hueco_libre);

	}
	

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