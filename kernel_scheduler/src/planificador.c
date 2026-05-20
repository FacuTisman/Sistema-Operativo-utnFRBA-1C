#include "planificador.h"

t_queue *cola_new = NULL;
t_queue *cola_ready = NULL;
t_queue *cola_running = NULL;
t_queue *cola_blocked = NULL;
t_queue *cola_blocked_susp = NULL;
t_queue *cola_ready_susp = NULL;


sem_t sem_hay_proceso_en_new;
sem_t sem_cpu_libre;
sem_t sem_hay_proceso_en_ready;   


char* algoritmo_actual;     
int quantum_ms; 

t_list* lista_cpus;
t_list* lista_ios;
t_list* lista_mutex;

pthread_mutex_t mutex_ios = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready_susp = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block_susp = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_running = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_t mutex_lista_mutex = PTHREAD_MUTEX_INITIALIZER;

void syscall_mutex_create(char* nombre) {
    pthread_mutex_lock(&mutex_lista_mutex);

    // Verificar que no exista ya uno con ese nombre
    // (list_any_satisfy recorre la lista buscando condición verdadera)
    bool ya_existe = list_any_satisfy(lista_mutex, (void*) comparar_nombre_mutex);

    if (!ya_existe) {
        t_mutex_simulado* nuevo = malloc(sizeof(t_mutex_simulado));
        nuevo->nombre        = strdup(nombre);
        nuevo->tomado        = 0;
        nuevo->proceso_dueño = NULL;
        nuevo->cola_espera   = queue_create();
        list_add(lista_mutex, nuevo);
    }

    pthread_mutex_unlock(&mutex_lista_mutex);
}

void syscall_mutex_lock(t_pcb* proceso, char* nombre) {
    pthread_mutex_lock(&mutex_lista_mutex);
        t_mutex_simulado* mutex = buscar_mutex(nombre); // list_find por nombre
    pthread_mutex_unlock(&mutex_lista_mutex);

    if (mutex == NULL) {
        log_error(scheduler_logger, "(%d) intentó lockear mutex inexistente: %s",
                  proceso->pid, nombre);
        return;
    }

    if (!mutex->tomado) {
        // Mutex libre → el proceso lo toma y sigue ejecutando
        mutex->tomado        = 1;
        mutex->proceso_dueño = proceso;
        log_info(scheduler_logger, "## (%d) Toma el Mutex %s", proceso->pid, nombre);

        // La CPU sigue ejecutando, no hay que bloquear nada

    } else {
        // Mutex ocupado → el proceso se bloquea
        log_info(scheduler_logger, "## (%d) Toma el Mutex %s", proceso->pid, nombre);

        queue_push(mutex->cola_espera, proceso);

        pthread_mutex_lock(&mutex_block);
            cambiar_estado(proceso, BLOCKED);
        pthread_mutex_unlock(&mutex_block);

        // La CPU quedó libre
        sem_post(&sem_cpu_libre);
    }
}

void syscall_mutex_unlock(t_pcb* proceso, char* nombre) {
    t_mutex_simulado* mutex = buscar_mutex(nombre);

    if (mutex == NULL || mutex->proceso_dueño != proceso) {
        log_error(scheduler_logger, "(%d) intentó unlockear mutex que no le pertenece: %s",
                  proceso->pid, nombre);
        return;
    }

    log_info(scheduler_logger, "## (%d) Libera el Mutex %s", proceso->pid, nombre);

    if (queue_is_empty(mutex->cola_espera)) {
        // Nadie esperaba → mutex queda libre
        mutex->tomado        = 0;
        mutex->proceso_dueño = NULL;

    } else {
        // Hay alguien esperando → se lo damos directamente
        t_pcb* siguiente = queue_pop(mutex->cola_espera);
        mutex->proceso_dueño = siguiente;
        // mutex->tomado sigue en 1, solo cambia el dueño

        log_info(scheduler_logger, "## (%d) Toma el Mutex %s", siguiente->pid, nombre);

        // BLOCKED → READY
        pthread_mutex_lock(&mutex_ready);
            cambiar_estado(siguiente, READY);
        pthread_mutex_unlock(&mutex_ready);

        sem_post(&sem_hay_proceso_en_ready);
    }
}

void inicializar_planificadores(void){
    cola_new          = queue_create();
    cola_ready        = queue_create();
    cola_running      = queue_create();
    cola_blocked      = queue_create();
    cola_blocked_susp = queue_create();
    cola_ready_susp   = queue_create();
    algoritmo_actual = config_get_string_value(scheduler_config,"PLANIFICATION_ALGORITHM");  
    if(algoritmo_actual=="RR"){   
        quantum_ms = config_get_int_value(scheduler_config,"RR_QUANTUM"); 
    }
    lista_cpus = list_create();
    lista_ios = list_create();

    sem_init(&sem_hay_proceso_en_new, 0, 0);
    sem_init(&sem_cpu_libre,          0, 0); 
    sem_init(&sem_hay_proceso_en_ready, 0, 0);

    iniciar_planificador_LP();
    //iniciar_planificador_MP();
    iniciar_planificador_CP();
}

void iniciar_planificador_LP(){
    pthread_t hilo_largo_plazo;
	pthread_create(&hilo_largo_plazo, NULL,(void *) planificador_largo_plazo, NULL);
	pthread_detach(hilo_largo_plazo);  
}

void iniciar_planificador_CP(void) {
    pthread_t hilo_corto_plazo;
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);
}

char* nombre_estado(t_estado estado) {
    switch (estado) {
        case NEW:          return "NEW";
        case READY:        return "READY";
        case RUNNING:      return "RUNNING";
        case BLOCKED:      return "BLOCKED";
        case SUSP_BLOCKED: return "SUSP_BLOCKED";
        case SUSP_READY:   return "SUSP_READY";
        default:           return "DESCONOCIDO";
    }
}

pthread_mutex_t obtener_mutex(t_estado estado){
    switch(estado){
        case NEW:          
            return mutex_new;
        case READY:        
            return mutex_ready;
        case RUNNING:      
            return mutex_running;
        case BLOCKED:      
            return mutex_block;
        case SUSP_BLOCKED: 
            return mutex_block_susp;
        case SUSP_READY:   
            return mutex_ready_susp;
        default :
            log_error(scheduler_logger,"NO ENCONTRO MUTEX");
            break;
    }
}

void cambiar_estado(t_pcb *proceso, t_estado nuevo_estado)
{
    t_estado estado_anterior = proceso->estado;
    proceso->estado = nuevo_estado;

    t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
    if (cola_destino!= NULL){
        pthread_mutex_t mutex= obtener_mutex(nuevo_estado);

        pthread_mutex_lock(&mutex);
            queue_push(cola_destino, proceso);
        pthread_mutex_lock(&mutex);
    }

    log_info(scheduler_logger, " (%d) pasa de estado %s a estado %s", proceso->pid, nombre_estado(estado_anterior), nombre_estado(nuevo_estado)); // pasar el enum a string
}


t_queue *obtener_cola_destino(t_estado estado)
{
    switch (estado)
    {
    case READY:
        return cola_ready;
    case RUNNING:
        return cola_running;
    case BLOCKED:
        return cola_blocked;
    case SUSP_BLOCKED:
        return cola_blocked_susp;
    case SUSP_READY:
        return cola_ready_susp;

    default:
        return NULL;
    }
}


t_pcb *seleccionar_proceso(char* algoritmo) 
{

    if(algoritmo=="FIFO" || algoritmo =="RR"){
        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso_obtenido = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_ready);
        return;
    }
    else if(algoritmo == "CMN"){  
        return seleccionar_proceso_cmn();
    }
    else {
        log_error(scheduler_logger, "NO SE ENCONTRO ALGORITMO");
    }
}

t_pcb* seleccionar_proceso_cmn(){
    queue_pop(cola_ready);
}



void* planificador_largo_plazo() {
    while (1) {
        // Espera hasta que haya un proceso en la cola de new
        sem_wait(&sem_hay_proceso_en_new);

        pthread_mutex_lock(&mutex_new); // busca el proceso y bloquea que no entre otro proceso
            t_pcb* proceso = queue_pop(cola_new); //region critica
        pthread_mutex_unlock(&mutex_new); // desbloquea
        

        if (proceso == NULL )   // por las dudas
            continue;


        // NEW → READY 
        pthread_mutex_lock(&mutex_ready);
            cambiar_estado(proceso, READY);
        pthread_mutex_unlock(&mutex_ready);

        // Avisamos al corto plazo que hay algo nuevo en READY
        sem_post(&sem_hay_proceso_en_ready);
    }
    return NULL;
}



void* planificador_corto_plazo() {
    while (1) {
        
        sem_wait(&sem_hay_proceso_en_ready);
        sem_wait(&sem_cpu_libre);

     
        pthread_mutex_lock(&mutex_ready);
            t_pcb* proceso = seleccionar_proceso(algoritmo_actual);
        pthread_mutex_unlock(&mutex_ready);

        if (proceso == NULL) {
            // No debería pasar si los semáforos están bien, pero por las dudas
            log_error(scheduler_logger,"HUBO UN ERROR Y NO SE PUDO SELECCIONAR UN PROCESO");
            sem_post(&sem_cpu_libre);
            continue;
        }

        // Buscar CPU libre
        pthread_mutex_lock(&mutex_cpus);
            t_cpu* cpu = obtener_cpu_libre();
        pthread_mutex_unlock(&mutex_cpus);

        // Mandar proceso a la CPU
        cambiar_estado(proceso, RUNNING);
        cpu->estado_ocupacion = 1; 
        cpu->pid_ejecutandose = proceso->pid;

        // Enviamos el PID a la CPU por su socket
        send(cpu->socket_cpu, &proceso->pid, sizeof(int), 0); 

        // Si es RR, lanzamos el timer del quantum en un hilo aparte
        if (algoritmo_actual == RR) {
            int* socket_cpu_ptr = malloc(sizeof(int));
            *socket_cpu_ptr = cpu->socket_cpu;
            pthread_t hilo_quantum;
            pthread_create(&hilo_quantum, NULL, manejar_quantum, socket_cpu_ptr);
            pthread_detach(hilo_quantum);
            
        }
    }
    return NULL;
}

t_cpu* obtener_cpu_libre(){
    return list_find(lista_cpus, estado_ocupacion==0);
}

void* manejar_quantum(void* arg) {
    int socket_cpu = *(int*)arg;
    free(arg);

    usleep(quantum_ms*1000);
    
    // Mandar interrupción a la CPU (código de operación que ella entienda)
    op_code interrupcion = FIN_QUANTUM;   
    send(socket_cpu, &interrupcion, sizeof(int), 0);

    return NULL;
}



void manejar_io(t_pcb* proceso, char* tipo_io, int param) {
    // 1. Buscar una IO del tipo pedido
    pthread_mutex_lock(&mutex_ios);
        t_io* io = list_find(lista_ios, (void*) buscar_io_por_tipo); // ver abajo
    pthread_mutex_unlock(&mutex_ios);

    if (io == NULL) {
        log_error(scheduler_logger, "No hay modulo IO de tipo %s conectado", tipo_io);
        return;
    }

    // 2. Proceso pasa a BLOCKED
    pthread_mutex_lock(&mutex_block);
        cambiar_estado(proceso, BLOCKED);
    pthread_mutex_unlock(&mutex_block);

    // Log obligatorio del enunciado
    log_info(scheduler_logger, "## (%d) - Solicitó syscall: %s", proceso->pid, tipo_io);

    // 3. Lanzar hilo que envía el pedido a IO y espera la respuesta
    t_args_io* args = malloc(sizeof(t_args_io));
    args->proceso = proceso;
    args->io      = io;
    args->param   = param;

    pthread_t hilo;
    pthread_create(&hilo, NULL, hilo_atender_io, args);
    pthread_detach(hilo);
}

void* hilo_atender_io(void* arg) {
    t_args_io* args   = (t_args_io*) arg;
    t_pcb*     proceso = args->proceso;
    t_io*      io      = args->io;
    int        param   = args->param; // tiempo sleep, cadena de caracteres, 
    free(args);

    // Enviar el pedido al módulo IO (PID + parámetro)
    // El protocolo exacto depende de lo que acuerden con el módulo IO
    t_paquete* paquete = crear_paquete(IO_REQUEST);
    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    agregar_a_paquete(paquete, &param, sizeof(int));
    enviar_paquete(paquete, io->socket_io);
    eliminar_paquete(paquete);

    // Esperar respuesta del módulo IO (bloquea este hilo, no el planificador)
    int respuesta = recibir_operacion(io->socket_io);
    // respuesta == IO_FINALIZADA (el op_code que definan)

    log_info(scheduler_logger, "## (%d) finalizó IO y pasa a READY / SUSP. READY",
             proceso->pid);

    // BLOCKED → READY
    pthread_mutex_lock(&mutex_ready);
        cambiar_estado(proceso, READY);
    pthread_mutex_unlock(&mutex_ready);


    sem_post(&sem_hay_proceso_en_ready);

    return NULL;
}

// A CHEQUEAR

void atender_cpu(t_cpu* cpu) {
    while (1) {
        op_code cod_op = recibir_operacion(cpu->socket_cpu);

        if (cod_op == -1) {
            log_warning(scheduler_logger, "CPU desconectada (socket %d)", cpu->socket_cpu);
            // Marcar CPU como libre por si el proceso estaba ejecutando
            pthread_mutex_lock(&mutex_cpus);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
            pthread_mutex_unlock(&mutex_cpus);
            sem_post(&sem_cpu_libre);
            break;
        }

        // Buscar el PCB del proceso que está corriendo en esta CPU
        t_pcb* proceso = buscar_proceso_por_pid(cpu->pid_ejecutandose);

        switch (cod_op) {

            case SYSCALL_IO_SLEEP: {
                int ms = recibir_int(cpu->socket_cpu);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: SLEEP",
                         proceso->pid);
                // CPU queda libre
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);          
                manejar_io(proceso, "SLEEP", ms);
                break;
            }

            case SYSCALL_IO_STDIN: {
                int tamanio = recibir_int(cpu->socket_cpu);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: STDIN",
                         proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);
                manejar_io(proceso, "STDIN", tamanio);
                break;
            }

            case SYSCALL_IO_STDOUT: {
                int tamanio = recibir_int(cpu->socket_cpu);
                log_info(scheduler_logger, "## (%d) - Solicitó syscall: STDOUT",
                         proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);
                manejar_io(proceso, "STDOUT", tamanio);
                break;
            }

            case SYSCALL_MUTEX_CREATE: {
                char* nombre = recibir_string(cpu->socket_cpu);
                syscall_mutex_create(nombre);
                free(nombre);
                // No bloquea al proceso, sigue ejecutando
                break;
            }

            case SYSCALL_MUTEX_LOCK: {
                char* nombre = recibir_string(cpu->socket_cpu);
                // mutex_lock puede bloquear al proceso (ver adentro)
                // si bloquea: libera la CPU internamente
                syscall_mutex_lock(proceso, nombre, cpu);
                free(nombre);
                break;
            }

            case SYSCALL_MUTEX_UNLOCK: {
                char* nombre = recibir_string(cpu->socket_cpu);
                syscall_mutex_unlock(proceso, nombre);
                free(nombre);
                break;
            }

            case SYSCALL_EXIT: {
                log_info(scheduler_logger, "## (%d) finalizó su ejecución con motivo de EXIT",
                         proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;
                sem_post(&sem_cpu_libre);          // ← punto b)
                // Liberar PCB, notificar a Kernel Memory, etc.
                finalizar_proceso(proceso);
                break;
            }

            case FIN_QUANTUM: {
                // La CPU nos avisa que recibió la interrupción y devuelve el proceso
                log_info(scheduler_logger, "## (%d) - Desalojado por fin de quantum",
                         proceso->pid);
                cpu->estado_ocupacion = 0;
                cpu->pid_ejecutandose = -1;

                // RUNNING → READY (va al final de la cola)
                pthread_mutex_lock(&mutex_ready);
                    cambiar_estado(proceso, READY);
                pthread_mutex_unlock(&mutex_ready);

                sem_post(&sem_cpu_libre);
                sem_post(&sem_hay_proceso_en_ready);
                break;
            }

            default:
                log_warning(scheduler_logger, "Operación desconocida recibida de CPU: %d", cod_op);
                break;
        }
    }
}