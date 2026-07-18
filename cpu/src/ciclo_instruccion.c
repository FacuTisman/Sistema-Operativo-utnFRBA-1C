#include "ciclo_instruccion.h"
#include "conexiones_memory_stick.h"


t_log* logger_cpu = NULL;
bool seguir_ejecutando = true;
bool fue_exit = false;
bool interrupcion_pendiente = false;
uint32_t tamanio_segmento_max = 0; 

int esperar_procesos_del_scheduler(int socket_scheduler){
    int op_code = recibir_operacion(socket_scheduler);

    while (op_code == FIN_QUANTUM || op_code == DESALOJO_PRIORIDAD) {
        log_warning(logger_cpu, "Interrupción fantasma purgada.");
        op_code = recibir_operacion(socket_scheduler);
    }

    t_list* datos = recibir_paquete(socket_scheduler);
    int* pid_ptr = list_get(datos, 0);
    int pid = *pid_ptr;
    
    list_destroy_and_destroy_elements(datos, free);
    return pid;
}

t_contextoEjecucion* solicitar_contexto(int socket_memory, int pid){
    t_paquete* enviar_pid = crear_paquete(OBTENER_CONTEXTO);
    agregar_a_paquete(enviar_pid, &pid, sizeof(int));
    enviar_paquete(enviar_pid, socket_memory);
    eliminar_paquete(enviar_pid);
    
    int cod_op = recibir_operacion_km(socket_memory); 
    if(cod_op != CONTEXTO) {
        log_error(logger_cpu, "Esperaba CONTEXTO, llegó: %d", cod_op);
    }
    
    t_contextoEjecucion* contexto_obtenido = recibir_contexto(socket_memory);
    
    return contexto_obtenido;
}

void actualizarContexto(t_contextoEjecucion* contexto, int socket_memory){
    //hay que ver, hay repeticion de logica con el de hello.c
    t_paquete* contexto_proceso = crear_paquete(ACTUALIZAR_CONTEXTO);
	agregar_a_paquete(contexto_proceso,&contexto->PC,sizeof(uint32_t));
	agregar_a_paquete(contexto_proceso,&contexto->pid,sizeof(int));
	agregar_a_paquete(contexto_proceso,&contexto->registros, sizeof(t_registrosCpu));

	int cant = list_size(contexto->tabla_segmentos);
    agregar_a_paquete(contexto_proceso, &cant, sizeof(int));
    
    // Después cada segmento
    for (int i = 0; i < cant; i++) {
        t_segmento* seg = list_get(contexto->tabla_segmentos, i);
        agregar_a_paquete(contexto_proceso, seg, sizeof(t_segmento));
    }
    
    enviar_paquete(contexto_proceso, socket_memory);
    eliminar_paquete(contexto_proceso);
}

int check_interrupt(int socket_sc) {

    if (interrupcion_pendiente) {
        interrupcion_pendiente = false;
        return FIN_QUANTUM;
    }

    int interrupcion;
    
    if(recv(socket_sc, &interrupcion, sizeof(int), MSG_PEEK | MSG_DONTWAIT) > 0) {
        
        if (interrupcion == FIN_QUANTUM || interrupcion == 54 || interrupcion == COMPACTACION || interrupcion==56 || interrupcion==DESALOJO_PRIORIDAD || interrupcion == 55) {
            recv(socket_sc, &interrupcion, sizeof(int), MSG_DONTWAIT);
            return interrupcion;
        }
        
        return 0; 
    }
    return 0; // no había nada, no hay interrupción
}


char* fetch(t_contextoEjecucion* contexto, int socket_memory){
    t_paquete* paquete_instruccion = crear_paquete(OBTENER_INSTRUCCION);
    agregar_a_paquete(paquete_instruccion, &contexto->PC, sizeof(u_int32_t)); 
    agregar_a_paquete(paquete_instruccion, &contexto->pid, sizeof(int));
    enviar_paquete(paquete_instruccion, socket_memory);
    eliminar_paquete(paquete_instruccion);


    recibir_operacion_km(socket_memory);

    t_list* valores = recibir_paquete(socket_memory);
    char* instruccion_recibida = strdup((char*) list_get(valores, 0));
    list_destroy_and_destroy_elements(valores, free);

    log_info(logger_cpu,"## PID: %d - FETCH - Program Counter: %d", contexto->pid, contexto->PC);

    return instruccion_recibida;
}

void decode_y_execute(t_contextoEjecucion* contexto, char* instruccion,int pid, int socket_memory, int socket_scheduler) {

    char** partes = string_split(instruccion, " ");
    char* operacion = partes[0];

    bool pc_modificado = false;
    //seguir_ejecutando = true;

    t_instruccion_cpu tipo = obtener_tipo_instruccion(operacion);

    char* parametros = instruccion + strlen(operacion);
    while (*parametros == ' ') parametros++;
    log_info(logger_cpu, "## PID: %d - Ejecutando: %s - %s", contexto->pid, operacion, parametros);

    switch(tipo) {

        case NOOP:
            // No hace nada. Al final se incrementa PC.
            break;

        case SET: {
            char* reg = partes[1];
            uint32_t valor = atoi(partes[2]);

            log_info(logger_cpu, "PID: %d - SET %s = %u", contexto->pid, reg, valor);

            if (strcmp(reg, "PC") == 0) {
                contexto->PC = valor;
                pc_modificado = true;
            } else {
                asignar_registro(contexto, reg, valor);
            }
            break;
        }

        
        case SUM: {
            char* reg_destino = partes[1];
            char* reg_origen = partes[2];
            
            uint32_t valor_destino = obtener_registro(contexto, reg_destino);
            uint32_t valor_origen = obtener_registro(contexto, reg_origen);

            log_info(logger_cpu, "PID: %d - SUM %s (%u) + %s (%u) = %u",
                    contexto->pid, reg_destino, valor_destino,
                    reg_origen, valor_origen,
                    valor_destino + valor_origen);

            asignar_registro(contexto, reg_destino, valor_destino + valor_origen);
            break;
        }


        case SUB: {
            char* reg_destino = partes[1];
            char* reg_origen = partes[2];

            uint32_t valor_destino = obtener_registro(contexto, reg_destino);
            uint32_t valor_origen = obtener_registro(contexto, reg_origen);

            log_info(logger_cpu, "PID: %d - SUB %s (%u) - %s (%u) = %u",
                    contexto->pid, reg_destino, valor_destino,
                    reg_origen, valor_origen,
                    valor_destino - valor_origen);

            asignar_registro(contexto, reg_destino, valor_destino - valor_origen);
            break;
        }

        case JNZ: {
            char* reg_jnz = partes[1];
            uint32_t nuevo_pc = atoi(partes[2]);
            uint32_t valor_jnz = obtener_registro(contexto, reg_jnz);

            if (valor_jnz != 0) {
                contexto->PC = nuevo_pc;
                pc_modificado = true;
            }
            break;
        }

        case COPY_MEM:{
            char* reg_tamanio = partes[1];

            uint32_t tamanio = obtener_registro(contexto, reg_tamanio);

            uint32_t dir_logica_origen = contexto->registros.SI;
            uint32_t dir_logica_destino = contexto->registros.DI;

            uint32_t dir_fisica_origen, dir_fisica_destino;

            bool origen_valido = traducir_direccion_mmu(contexto, dir_logica_origen, tamanio, &dir_fisica_origen);

            if (!origen_valido) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                pc_modificado = true;
                break;
            }

            bool destino_valido = traducir_direccion_mmu(contexto, dir_logica_destino, tamanio, &dir_fisica_destino);

            if (!destino_valido) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                pc_modificado = true;
                break;
            }

            void* valor_leido = leer_de_sticks_responsables(dir_fisica_origen, tamanio);
            if(valor_leido == NULL) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                break;
            }
            
           bool ok = escribir_en_sticks_responsables(dir_fisica_destino, tamanio, valor_leido);

            free(valor_leido);

            if (!ok) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                break;
            }
            else{
                log_info(logger_cpu, "PID: %d - COPY_MEM - Copia de memoria exitosa. Origen física: %u - Destino física: %u - Tamaño: %u",
                    contexto->pid, dir_fisica_origen, dir_fisica_destino, tamanio);
            }

            break;
    }
        case MOV_IN:{
            char* reg_datos = partes[1];

            uint32_t dir_logica = contexto->registros.SI; // Tomamos la dirección lógica que está en SI
            uint32_t tam_registro = obtener_tamanio_registro(reg_datos); // Obtenemos el tamaño del registro al que vamos a escribir

            uint32_t dir_fisica;

            bool dir_valida = traducir_direccion_mmu(contexto, dir_logica, tam_registro, &dir_fisica);

            if (!dir_valida) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                fue_exit = true;
                break;
            }

            void* valor_leido = leer_de_sticks_responsables(dir_fisica, tam_registro);
            if(valor_leido == NULL) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                break;
            }
            
            uint32_t valor = 0;
            memcpy(&valor, valor_leido, tam_registro);
            
            asignar_registro(contexto, reg_datos, valor);

            free(valor_leido);

            log_info(logger_cpu, "PID: %d - Acción: LEER - Dirección Física: %u - Valor: %u",
                    contexto->pid, dir_fisica, valor);

            log_info(logger_cpu, "PID: %d - MOV_IN - Dirección lógica: %u traducida a física: %u - Valor leído: %u",
                    contexto->pid, dir_logica, dir_fisica, valor);
            
            break;
        }
        case MOV_OUT:{

            char* reg_datos = partes[1];
            
            uint32_t dir_logica = contexto->registros.DI; // Tomamos la dirección lógica que está en DI
            uint32_t tam_registro = obtener_tamanio_registro(reg_datos);
            uint32_t valor_a_escribir = obtener_registro(contexto, reg_datos);

            uint32_t dir_fisica;

            bool dir_valida = traducir_direccion_mmu(contexto, dir_logica, tam_registro, &dir_fisica);
            if (!dir_valida) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                fue_exit = true;
                break;
            }

            bool ok = escribir_en_sticks_responsables(dir_fisica, tam_registro, &valor_a_escribir);
            if (!ok) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                break;
            }
            else{
                log_info(logger_cpu, "PID: %d - Acción: ESCRIBIR - Dirección Física: %u - Valor: %u",
                    contexto->pid, dir_fisica, valor_a_escribir);

                log_info(logger_cpu, "PID: %d - MOV_OUT - Dirección lógica: %u traducida a física: %u - Valor escrito: %u",
                    contexto->pid, dir_logica, dir_fisica, valor_a_escribir);
            }
            

            break;
        }
        case MUTEX_CREATE: {
            op_code cod_op = SYSCALL_MUTEX_CREATE;
            char* nombre_mutex = partes[1];
            t_paquete* paquete = crear_paquete(cod_op); 
            
            agregar_a_paquete(paquete, nombre_mutex, strlen(nombre_mutex) + 1);

            mandar_syscall(socket_scheduler, paquete);
            
            break;
        }

        case MUTEX_LOCK: {
            op_code cod_op = SYSCALL_MUTEX_LOCK;
            char* nombre_mutex = partes[1];
            t_paquete* paquete = crear_paquete(cod_op); 
            
            agregar_a_paquete(paquete, nombre_mutex, strlen(nombre_mutex) + 1);

            mandar_syscall(socket_scheduler, paquete);
            
            int op_recibido = recibir_operacion(socket_scheduler);
            
            while (op_recibido == FIN_QUANTUM || op_recibido == DESALOJO_PRIORIDAD) {
                log_warning(logger_cpu, "Llegó interrupción (%d) mientras esperaba MUTEX", op_recibido);
                interrupcion_pendiente = true;
                // Volvemos a leer para agarrar la verdadera respuesta del MUTEX
                op_recibido = recibir_operacion(socket_scheduler);
            }
            
            t_list* paquete_recibido = recibir_paquete(socket_scheduler);
            int* estado_ptr = list_get(paquete_recibido, 0);
            t_estado estado_recibido = *estado_ptr;
            list_destroy_and_destroy_elements(paquete_recibido, free);

            if (estado_recibido == BLOCKED) { //corta la ejecucion                
                finalizar_syscall_bloqueante(contexto, &pc_modificado, &seguir_ejecutando);
            } 
            break;
        }

        case MUTEX_UNLOCK: {
            op_code cod_op = SYSCALL_MUTEX_UNLOCK;
            char* nombre_mutex = partes[1];
            t_paquete* paquete = crear_paquete(cod_op); 
            
            agregar_a_paquete(paquete, nombre_mutex, strlen(nombre_mutex) + 1);

            mandar_syscall(socket_scheduler, paquete);
            
            
            break;
        }

        case MEM_ALLOC:{
            op_code cod_op = SYSCALL_MEM_ALLOC;
            
            int id_segmento = atoi(partes[1]);
            int tamanio_segmento = atoi(partes[2]);

            t_paquete* paquete = crear_paquete(cod_op);
            agregar_a_paquete(paquete, &id_segmento, sizeof(int));
            agregar_a_paquete(paquete, &tamanio_segmento, sizeof(int));
            agregar_a_paquete(paquete, &contexto->pid, sizeof(int));

            mandar_syscall(socket_scheduler, paquete);
            int op_confirmacion = recibir_operacion(socket_scheduler);
            while (op_confirmacion == FIN_QUANTUM || op_confirmacion == DESALOJO_PRIORIDAD) {
                log_warning(logger_cpu, "Llegó interrupción (%d) mientras esperaba confirmación de memoria", op_confirmacion);
                interrupcion_pendiente = true;
                op_confirmacion = recibir_operacion(socket_scheduler);
            }
            t_list* confirmacion = recibir_paquete(socket_scheduler);
            int ok = *(int*) list_get(confirmacion, 0);
            list_destroy_and_destroy_elements(confirmacion, free);

            if (ok == 0) {
                // El proceso fue finalizado por OOM: no pedimos ni actualizamos contexto.
                seguir_ejecutando = false;
                fue_exit = true;
                break;
            }

            t_contextoEjecucion* con_actualizado = solicitar_contexto(socket_memory, contexto->pid);


            list_destroy_and_destroy_elements(contexto->tabla_segmentos, free);


            contexto->tabla_segmentos = con_actualizado->tabla_segmentos;


            free(con_actualizado);

            break;
        }

        case MEM_FREE: {
            op_code cod_op = SYSCALL_MEM_FREE;
            
            int id_segmento = atoi(partes[1]);

            t_paquete* paquete = crear_paquete(cod_op);
            agregar_a_paquete(paquete, &id_segmento, sizeof(int));
            agregar_a_paquete(paquete, &contexto->pid, sizeof(int));

            mandar_syscall(socket_scheduler, paquete);
            int op_confirmacion = recibir_operacion(socket_scheduler);
            while (op_confirmacion == FIN_QUANTUM || op_confirmacion == DESALOJO_PRIORIDAD) {
                log_warning(logger_cpu, "Llegó interrupción (%d) mientras esperaba confirmación de memoria", op_confirmacion);
                interrupcion_pendiente = true;
                op_confirmacion = recibir_operacion(socket_scheduler);
            }
            t_list* confirmacion = recibir_paquete(socket_scheduler);
            int ok = *(int*) list_get(confirmacion, 0);
            list_destroy_and_destroy_elements(confirmacion, free);

            if (ok == 0) {
                // El proceso fue finalizado: no pedimos ni actualizamos contexto.
                seguir_ejecutando = false;
                fue_exit = true;
                break;
            }

            t_contextoEjecucion* con_actualizado = solicitar_contexto(socket_memory, contexto->pid);


            list_destroy_and_destroy_elements(contexto->tabla_segmentos, free);


            contexto->tabla_segmentos = con_actualizado->tabla_segmentos;


            free(con_actualizado);

            break;
        }

        case SLEEP: {
            op_code cod_op = SYSCALL_IO_SLEEP;
            int tiempo_ms = atoi(partes[1]);
            t_paquete* paquete = crear_paquete(cod_op); 
            
            agregar_a_paquete(paquete, &tiempo_ms, sizeof(int));

            mandar_syscall(socket_scheduler, paquete);
            finalizar_syscall_bloqueante(contexto, &pc_modificado, &seguir_ejecutando);
            break;
        }

        case STDOUT: {
            op_code cod_op = SYSCALL_IO_STDOUT;
            char* reg_dir = partes[1]; 
            char* reg_tam = partes[2];  

            uint32_t dir_logica = obtener_registro(contexto, reg_dir);
            uint32_t tam_registro = obtener_registro(contexto, reg_tam);

            uint32_t dir_fisica;

            // Solo validamos bounds y SEG_FAULT acá; la traducción real a física
            // la hace Kernel Memory al momento de leer (post-compactación).
            bool dir_valida = traducir_direccion_mmu(contexto, dir_logica, tam_registro, &dir_fisica);

            if (!dir_valida) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                break;
            }

            t_paquete* paquete = crear_paquete(cod_op);
            agregar_a_paquete(paquete, &dir_logica, sizeof(uint32_t));
            agregar_a_paquete(paquete, &tam_registro, sizeof(uint32_t));
            agregar_a_paquete(paquete, &contexto->pid, sizeof(int));

            mandar_syscall(socket_scheduler, paquete);
            finalizar_syscall_bloqueante(contexto, &pc_modificado, &seguir_ejecutando);
            break;
        }

        case STDIN: {
            op_code cod_op = SYSCALL_IO_STDIN;
            char* reg_dir = partes[1]; 
            char* reg_tam = partes[2];  

            uint32_t dir_logica = obtener_registro(contexto, reg_dir);
            uint32_t tam_registro = obtener_registro(contexto, reg_tam);

            uint32_t dir_fisica;
            // Solo validamos bounds y SEG_FAULT acá; la traducción real a física
            // la hace Kernel Memory al momento de escribir (post-compactación).
            bool dir_valida = traducir_direccion_mmu(contexto, dir_logica, tam_registro, &dir_fisica);

            if (!dir_valida) {
                enviar_a_scheduler(contexto->pid, SEG_FAULT, socket_scheduler);
                seguir_ejecutando = false;
                break;
            }

            t_paquete* paquete = crear_paquete(cod_op);
            agregar_a_paquete(paquete, &dir_logica, sizeof(uint32_t));
            agregar_a_paquete(paquete, &tam_registro, sizeof(uint32_t));
            agregar_a_paquete(paquete, &contexto->pid, sizeof(int));

            mandar_syscall(socket_scheduler, paquete);
            finalizar_syscall_bloqueante(contexto, &pc_modificado, &seguir_ejecutando);
            break;
        }

        case INIT_PROC: {
            op_code cod_op = SYSCALL_INIT_PROC; 
            char* path_proceso = partes[1];
            int prioridad = atoi(partes[2]);
            t_paquete* paquete = crear_paquete(cod_op); 
            agregar_a_paquete(paquete, path_proceso, strlen(path_proceso) + 1);
            agregar_a_paquete(paquete, &prioridad, sizeof(int));
            
            mandar_syscall(socket_scheduler, paquete);
            
            
            break;
        }

        case EXIT: {
            op_code cod_op = SYSCALL_EXIT;           
            t_paquete* paquete = crear_paquete(cod_op);
            agregar_a_paquete(paquete, &contexto->pid, sizeof(int));

            mandar_syscall(socket_scheduler, paquete);
            
            finalizar_syscall_bloqueante(contexto, &pc_modificado, &seguir_ejecutando);
            fue_exit=true;
            break;
        }

        default:
            log_error(logger_cpu, "PID: %d - Instrucción desconocida: %s", contexto->pid, operacion);
            break;
    }

    if (seguir_ejecutando && !pc_modificado) {
        contexto->PC++;
    }

    string_array_destroy(partes);
}

void destruir_contexto(t_contextoEjecucion* contexto){
    if(contexto == NULL) return;
    if(contexto->tabla_segmentos != NULL)
        list_destroy_and_destroy_elements(contexto->tabla_segmentos, free);
    free(contexto);
}

void enviar_a_scheduler(int pid, op_code interrupcion, int socket_scheduler){
    t_paquete* paquete_con_pid = crear_paquete(interrupcion);
    agregar_a_paquete(paquete_con_pid,&pid, sizeof(int));
    
    enviar_paquete(paquete_con_pid,socket_scheduler);
    eliminar_paquete(paquete_con_pid);

}

void ejecutar_ciclo_instruccion(t_contextoEjecucion* contexto,int pid, int socket_memory, int socket_scheduler){
    
    seguir_ejecutando = true;
    fue_exit=false;
    while(seguir_ejecutando) {
        char* instruccion = fetch(contexto, socket_memory);
        decode_y_execute(contexto, instruccion,pid, socket_memory, socket_scheduler);
        free(instruccion);

        
        // Check interrupt AL FINAL de cada ciclo
        int interrupcion = check_interrupt(socket_scheduler);
        if(interrupcion > 0) {
            log_warning(logger_cpu, "## Interrupción recibida");
            enviar_a_scheduler(contexto->pid, interrupcion, socket_scheduler);
            break;
            }
    }
    if(fue_exit==false){
        actualizarContexto(contexto, socket_memory);
        
    }
    
}


t_instruccion_cpu obtener_tipo_instruccion(char* operacion) {
    if (strcmp(operacion, "NOOP") == 0) return NOOP;

    if (strcmp(operacion, "SET") == 0) return SET;
    if (strcmp(operacion, "SUM") == 0) return SUM;
    if (strcmp(operacion, "SUB") == 0) return SUB;
    if (strcmp(operacion, "JNZ") == 0) return JNZ;

    if (strcmp(operacion, "MOV_IN") == 0) return MOV_IN;
    if (strcmp(operacion, "MOV_OUT") == 0) return MOV_OUT;
    if (strcmp(operacion, "COPY_MEM") == 0) return COPY_MEM;

    if (strcmp(operacion, "MUTEX_CREATE") == 0) return MUTEX_CREATE;
    if (strcmp(operacion, "MUTEX_LOCK") == 0) return MUTEX_LOCK;
    if (strcmp(operacion, "MUTEX_UNLOCK") == 0) return MUTEX_UNLOCK;

    if (strcmp(operacion, "MEM_ALLOC") == 0) return MEM_ALLOC;
    if (strcmp(operacion, "MEM_FREE") == 0) return MEM_FREE;

    if (strcmp(operacion, "SLEEP") == 0) return SLEEP;
    if (strcmp(operacion, "STDIN") == 0) return STDIN;
    if (strcmp(operacion, "STDOUT") == 0) return STDOUT;

    if (strcmp(operacion, "INIT_PROC") == 0) return INIT_PROC;
    if (strcmp(operacion, "EXIT") == 0) return EXIT;

    return DESCONOCIDA;
}

uint32_t obtener_registro(t_contextoEjecucion* contexto, const char* registro){

    if(strcmp(registro, "AX") == 0) return contexto->registros.AX;
    if(strcmp(registro, "BX") == 0 ) return contexto->registros.BX;
    if(strcmp(registro, "CX") == 0 ) return contexto->registros.CX; 
    if(strcmp(registro, "DX") == 0 ) return contexto->registros.DX;
    if(strcmp(registro, "EAX") == 0 ) return contexto->registros.EAX;
    if(strcmp(registro, "EBX") == 0 ) return contexto->registros.EBX;
    if(strcmp(registro, "ECX") == 0 ) return contexto->registros.ECX;
    if(strcmp(registro, "EDX") == 0 ) return contexto->registros.EDX;
    if(strcmp(registro, "SI") == 0 ) return contexto->registros.SI;
    if(strcmp(registro, "DI") == 0 ) return contexto->registros.DI;
    if(strcmp(registro, "PC") == 0 ) return contexto->PC;
    return 0;

}

void asignar_registro(t_contextoEjecucion* contexto, const char* registro, uint32_t valor){

    if(strcmp(registro, "AX") == 0 ) { 
        contexto->registros.AX = (uint8_t)valor; 
        return; 
    }

    if(strcmp(registro, "BX") == 0 ) { 
        contexto->registros.BX = (uint8_t)valor; 
        return; 
    }  

    if(strcmp(registro, "CX") == 0 ) { 
        contexto->registros.CX = (uint8_t)valor; 
        return; 
    }

    if(strcmp(registro, "DX") == 0 ) { 
        contexto->registros.DX = (uint8_t)valor; 
        return; 
    }

    if(strcmp(registro, "EAX") == 0 ) { 
        contexto->registros.EAX = valor;
        return; 
    }

    if(strcmp(registro, "EBX") == 0 ) { 
        contexto->registros.EBX = valor;
        return; 
    }

    if(strcmp(registro, "ECX") == 0 ) { 
        contexto->registros.ECX = valor;
        return; 
    }

    if(strcmp(registro, "EDX") == 0 ) { 
        contexto->registros.EDX = valor;
        return; 
    }

    if(strcmp(registro, "SI") == 0 ) { 
        contexto->registros.SI = valor;
        return; 
    }

    if(strcmp(registro, "DI") == 0 ) { 
        contexto->registros.DI = valor;
        return; 
    }

    log_error(logger_cpu, "Registro desconocido: %s", registro);


}

void mandar_syscall(int socket_cliente, t_paquete* paquete_a_mandar){
    enviar_paquete(paquete_a_mandar,socket_cliente);
    eliminar_paquete(paquete_a_mandar);// para liberar memoria del paquete después de enviarlo
}

void finalizar_syscall_bloqueante(t_contextoEjecucion* contexto, bool* pc_modificado, bool* seguir_ejecutando) {
    contexto->PC++;
    *pc_modificado = true;
    *seguir_ejecutando = false;
}


bool traducir_direccion_mmu(t_contextoEjecucion* contexto, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica){

    uint32_t num_segmento = dir_logica / tamanio_segmento_max; // división entera para obtener el número de segmento
    uint32_t offset = dir_logica % tamanio_segmento_max; // el resto es el offset dentro del 
    
    t_segmento* segmento = NULL;
    for(int i = 0; i < list_size(contexto->tabla_segmentos); i++){
        t_segmento* s = list_get(contexto->tabla_segmentos, i);
        if(s->id_segmento == num_segmento){
            segmento = s;
            break;
        }
    }

    if (segmento == NULL) {
        log_error(logger_cpu, "PID: %d - SEG_FAULT - Segmento inexistente: %u", contexto->pid, num_segmento);
        return false;
    }

    uint32_t tamanio_real_segmento = segmento->limite - segmento->base;

    if (offset + tamanio > tamanio_real_segmento) {
    log_error(logger_cpu, "PID: %d - SEG_FAULT - Offset: %u - Tamaño: %u - Límite: %u",contexto->pid, offset, tamanio, segmento->limite);
    return false;
    }

    *dir_fisica = segmento->base + offset;

    log_info(logger_cpu,
             "PID: %d - MMU - Dir lógica: %u - Segmento: %u - Desplazamiento: %u - Dir física: %u",
             contexto->pid,
             dir_logica,
             num_segmento,
             offset,
             *dir_fisica);

    return true;
}

uint32_t obtener_tamanio_registro(const char* registro) {

    if (strcmp(registro, "AX") == 0 || strcmp(registro, "BX") == 0 || strcmp(registro, "CX") == 0 || strcmp(registro, "DX") == 0) {
        return sizeof(uint8_t); // Registros de 8 bits
    }
    if (strcmp(registro, "EAX") == 0 || strcmp(registro, "EBX") == 0 || strcmp(registro, "ECX") == 0 || strcmp(registro, "EDX") == 0 || strcmp(registro, "SI") == 0 || strcmp(registro, "DI") == 0) {
        return sizeof(uint32_t); // Registros de 32 bits
    }

    log_error(logger_cpu, "Registro desconocido: %s", registro);
    return 0; // registro desconocido
}

t_memory_stick* buscar_stick_por_dir(uint32_t dir_fisica) {
    t_memory_stick* stick_encontrado = NULL;

    pthread_mutex_lock(&mutex_lista_ms); // CANDADO SOLO ACÁ
    for(int i = 0; i < list_size(lista_memory_sticks); i++) {
        t_memory_stick* ms = list_get(lista_memory_sticks, i);
        if(dir_fisica >= ms->offset_base && dir_fisica < (ms->offset_base + ms->tamanio)) {
            stick_encontrado = ms;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_ms); // SE LIBERA AL INSTANTE

    return stick_encontrado;
}

void* leer_de_sticks_responsables(uint32_t dir_fisica, uint32_t tam_registro) {
    void* buffer_final = malloc(tam_registro);
    uint32_t bytes_obtenidos = 0;
    uint32_t dir_actual = dir_fisica;

    while (bytes_obtenidos < tam_registro) {
        t_memory_stick* stick = buscar_stick_por_dir(dir_actual); // lock corto, solo acá

        if (stick == NULL) {
            log_error(logger_cpu, "Dirección %u fuera de rango", dir_actual);
            free(buffer_final);
            return NULL;
        }

        uint32_t bytes_restantes = tam_registro - bytes_obtenidos;
        uint32_t bytes_disponibles = (stick->offset_base + stick->tamanio) - dir_actual;
        uint32_t bytes_a_pedir = bytes_restantes < bytes_disponibles ? bytes_restantes : bytes_disponibles;

        // send/recv sin el mutex tomado
        t_paquete* paquete = crear_paquete(CPU_LEER_MEMORIA);
        agregar_a_paquete(paquete, &dir_actual, sizeof(uint32_t));
        agregar_a_paquete(paquete, &bytes_a_pedir, sizeof(uint32_t));
        enviar_paquete(paquete, stick->socket);
        eliminar_paquete(paquete);

        if (recibir_operacion(stick->socket) != MEMORIA_LEIDA) {
            log_error(logger_cpu, "Error leyendo de stick");
            free(buffer_final);
            return NULL;
        }

        t_list* datos = recibir_paquete(stick->socket);
        memcpy((char*)buffer_final + bytes_obtenidos, list_get(datos, 0), bytes_a_pedir);
        list_destroy_and_destroy_elements(datos, free);

        bytes_obtenidos += bytes_a_pedir;
        dir_actual += bytes_a_pedir;
    }
    return buffer_final;
}

bool escribir_en_sticks_responsables(uint32_t dir_fisica, uint32_t tam_registro, void* valor_a_escribir) {
    uint32_t bytes_escritos = 0;
    uint32_t dir_actual = dir_fisica;

    while (bytes_escritos < tam_registro) {
        t_memory_stick* stick = buscar_stick_por_dir(dir_actual); // lock corto, solo acá

        if (stick == NULL) {
            log_error(logger_cpu, "Dirección %u fuera de rango al escribir", dir_actual);
            return false;
        }

        uint32_t bytes_restantes = tam_registro - bytes_escritos;
        uint32_t bytes_disponibles = (stick->offset_base + stick->tamanio) - dir_actual;

        uint32_t bytes_a_escribir;
        if (bytes_restantes < bytes_disponibles) {
            bytes_a_escribir = bytes_restantes;
        } else {
            bytes_a_escribir = bytes_disponibles;
        }

        void* slice = (char*)valor_a_escribir + bytes_escritos;

        // send/recv sin el mutex tomado
        t_paquete* paquete = crear_paquete(CPU_ESCRIBIR_MEMORIA);
        agregar_a_paquete(paquete, &dir_actual, sizeof(uint32_t));
        agregar_a_paquete(paquete, slice, bytes_a_escribir);             
        agregar_a_paquete(paquete, &bytes_a_escribir, sizeof(uint32_t));
        enviar_paquete(paquete, stick->socket);
        eliminar_paquete(paquete);

        if (recibir_operacion(stick->socket) != MEMORIA_ESCRITA) {
            log_error(logger_cpu, "Error escribiendo en stick");
            return false;
        }
        t_list* ok = recibir_paquete(stick->socket);
        list_destroy_and_destroy_elements(ok, free);

        bytes_escritos += bytes_a_escribir;
        dir_actual += bytes_a_escribir;
    }

    return true;
}