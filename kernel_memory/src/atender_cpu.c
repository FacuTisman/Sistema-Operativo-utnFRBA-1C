
#include "atender_cpu.h"


void* atender_cpu(void* args){

	t_cpu_km* cpu = (t_cpu_km*) args;

	int socket_cliente = cpu->socket_cpu;

	send(socket_cliente, &SEGMENT_MAX_SIZE, sizeof(int), 0);
	
	while(1){
		int cod_op = recibir_operacion(socket_cliente);
		switch (cod_op) {
		case OBTENER_INSTRUCCION:
			usleep(INSTRUCTION_DELAY*1000);
			buscar_instruccion(socket_cliente);

			break;
		case OBTENER_CONTEXTO:
			obtener_contexto(socket_cliente);
			break;

		case ACTUALIZAR_CONTEXTO:
			actualizar_contexto(socket_cliente);
			break;
		
		case CONEXION_MS: {
			t_list* paquete=recibir_paquete(socket_cliente);
			list_destroy_and_destroy_elements(paquete, free);
			conectar_cpu_con_memory_sticks(socket_cliente);
			break;
		}
		case -1: {
			
			log_error(memory_logger, "## CPU %d desconectada",cpu->id_cpu);
			
			eliminar_cpu(cpu->id_cpu);

			liberar_conexion(socket_cliente);

			free(cpu);
			
			return NULL;
		}
		default:
                log_warning(memory_logger, "Operación desconocida recibida de CPU: %d", cod_op);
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

    if (pc == NULL || pid == NULL) {
        log_error(memory_logger, "Paquete inválido en buscar_instruccion (falta PC o PID)");
        list_destroy_and_destroy_elements(datos, free);
        return;
    }

    int valor_pc  = *pc;
    int valor_pid = *pid;
    list_destroy_and_destroy_elements(datos, free);

    log_info(memory_logger, "Buscando proceso PID: %d PC: %d", valor_pid, valor_pc);

	// Copiamos el path dentro del lock: así el puntero no puede ser liberado
	// por un SYSCALL_EXIT concurrente mientras leemos el archivo (que además
	// duerme INSTRUCTION_DELAY), y no sostenemos el mutex durante la lectura.
	pthread_mutex_lock(&mutex_procesos);
    	t_proceso* proceso = buscar_proceso(valor_pid);
    	if (proceso == NULL) {
    		pthread_mutex_unlock(&mutex_procesos);
    		log_error(memory_logger, "Proceso NULL para PID %d", valor_pid);
    		return;
    	}
    	if (proceso->path_instrucciones == NULL) {
    		pthread_mutex_unlock(&mutex_procesos);
    		log_error(memory_logger, "path_instrucciones es NULL para PID %d", valor_pid);
    		return;
    	}
    	char* path = strdup(proceso->path_instrucciones);
	pthread_mutex_unlock(&mutex_procesos);

	//leer la instruccion del numero "pc" del archivo
	char* instruccion = obtener_instruccion(path, valor_pc);
	free(path);

	t_paquete* paquete =crear_paquete(OBTENER_INSTRUCCION);

	if(instruccion == NULL){
		log_error(memory_logger, "## No se pudo leer instrucción para PID %d",valor_pid);
		
		agregar_a_paquete(paquete,instruccion,strlen(instruccion) + 1);
		enviar_paquete(paquete, socket_cliente);
		eliminar_paquete(paquete);
		return;
	}

	log_info(memory_logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s",
             valor_pid, valor_pc, instruccion);

	//mandar la instrucción a la CPU
	agregar_a_paquete(paquete,instruccion,strlen(instrucc ion) + 1);
	enviar_paquete(paquete, socket_cliente);
	eliminar_paquete(paquete);

	free(instruccion);

}

void obtener_contexto(int socket_cliente){

	//Tomar los datos de un paquete
	t_list* datos = recibir_paquete(socket_cliente);
	int* pid = list_get(datos,0);

	if (pid == NULL) {
		log_error(memory_logger, "Paquete inválido en obtener_contexto (sin PID)");
		list_destroy_and_destroy_elements(datos, free);
		return;
	}

	pthread_mutex_lock(&mutex_procesos);
		t_proceso* proceso = buscar_proceso(*pid);
		if (proceso == NULL) {
			pthread_mutex_unlock(&mutex_procesos);
			log_warning(memory_logger,
				"Se ignoró obtener contexto. El PID: %d no existe o ya finalizó.", *pid);
			list_destroy_and_destroy_elements(datos, free);
			return;
		}
		enviar_contexto(proceso->contexto, socket_cliente);
		log_info(memory_logger, "## PID: %d - Contexto enviado", *pid);
	pthread_mutex_unlock(&mutex_procesos);

	list_destroy_and_destroy_elements(datos, free);
}

void actualizar_contexto(int socket_cliente){
	t_contextoEjecucion* contexto_nuevo= recibir_contexto(socket_cliente);

	pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso1 = buscar_proceso(contexto_nuevo->pid);

    // 🛡️ BARRERA DE SEGURIDAD: Solo actualiza si el proceso sigue vivo
    if (proceso1 != NULL) {
        // Liberar la tabla vieja antes de adoptar la nueva (si no, el memcpy la deja huérfana)
        list_destroy_and_destroy_elements(proceso1->contexto->tabla_segmentos, free);
        memcpy(proceso1->contexto, contexto_nuevo, sizeof(t_contextoEjecucion));
        free(contexto_nuevo); // solo el wrapper; la tabla nueva ahora pertenece a proceso1
        log_info(memory_logger,"## PID: %d - Contexto actualizado", proceso1->contexto->pid);
    } else {
        log_warning(memory_logger,"Se ignoró actualización de contexto. El PID: %d ya finalizó.", contexto_nuevo->pid);
        list_destroy_and_destroy_elements(contexto_nuevo->tabla_segmentos, free);
        free(contexto_nuevo);
    }
    pthread_mutex_unlock(&mutex_procesos);
}

char* obtener_instruccion(char* path, int numero_linea){
	FILE* archivo = fopen(path, "r");
	if (archivo == NULL){
		log_error(memory_logger,"No se pudo abrir el archivo: %s", path);
		return NULL;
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

	return strdup("exit");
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

void conectar_cpu_con_memory_sticks(int socket_cpu){
	pthread_mutex_lock(&mutex_lista_ms);
		int cantidad_ms = list_size(lista_memory_stick);

		for(int i=0; i < cantidad_ms; i++){
			t_stick_km* ms;
			ms = list_get(lista_memory_stick,i);
			enviar_info_memory_stick(ms->info,socket_cpu);
		}
	pthread_mutex_unlock(&mutex_lista_ms);
}

void eliminar_cpu(int id_cpu ){

	bool es_esta_cpu(void* elemento){
		return ((t_cpu_km*)elemento)->id_cpu == id_cpu;		
	}

	pthread_mutex_lock(&mutex_lista_cpus);
		list_remove_by_condition(lista_cpus,es_esta_cpu);
	pthread_mutex_unlock(&mutex_lista_cpus);

}
