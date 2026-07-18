#include "planificador.h"
#include "extra.h"

t_queue *cola_new = NULL;
t_queue *cola_ready = NULL;
t_list *lista_running = NULL;
t_list *lista_blocked = NULL;
t_queue *cola_blocked_susp = NULL;
t_queue *cola_ready_susp = NULL;
t_queue **array_cmn = NULL;
t_queue *cola_entrada_blocked=NULL;


sem_t sem_hay_proceso_en_new;
sem_t sem_cpu_libre;
sem_t sem_hay_proceso_en_ready;   
sem_t sem_hay_proceso_en_blocked;
sem_t sem_hay_proceso_en_ready_susp;
sem_t sem_se_aniadio_memoria;
sem_t sem_gate_planificador;

char* algoritmo_actual;
char* flag_desalojo;
int quantum_ms; 
int suspension_timeout;

t_list* lista_cpus;
t_list* lista_tipos_io;
pthread_mutex_t mutex_lista_tipos = PTHREAD_MUTEX_INITIALIZER;
t_list* lista_mutex;
pthread_mutex_t mutex_conexion_memory= PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ios = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready_susp = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block_susp = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_running = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t* array_mutex_cmn=NULL;
pthread_mutex_t mutex_entrada_blocked= PTHREAD_MUTEX_INITIALIZER;
char** algoritmos_colas;
int cantidad_colas;

pthread_mutex_t mutex_lista_mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t cond_nueva_io = PTHREAD_COND_INITIALIZER;
pthread_mutex_t mutex_cond_io = PTHREAD_MUTEX_INITIALIZER;

t_mutex_simulado* buscar_mutex (char* nombre){
bool mismo_nombre(void* mutex){
    return strcmp(((t_mutex_simulado*)mutex)->nombre, nombre) == 0;
}
    return list_find(lista_mutex, mismo_nombre); //devuelve el elemento de la lista si coincide, sino NULL
}

void syscall_mutex_create(char* nombre) {

    pthread_mutex_lock(&mutex_lista_mutex); // puede pasar que 2 hilos vengan al mismo tiempo y creen ambos el mutex si el lock no engloba todo

    bool ya_existe = buscar_mutex(nombre) != NULL;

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

    } else {
        // Mutex ocupado → el proceso se bloquea
        log_info(scheduler_logger, "## (%d) se bloquea %s", proceso->pid, nombre);

        queue_push(mutex->cola_espera, proceso);

        if(proceso->prioridad_actual < mutex->proceso_dueño->prioridad_actual){
            t_pcb* dueño = mutex->proceso_dueño;
            int prio_vieja = dueño->prioridad_actual;
            dueño->prioridad_actual = proceso->prioridad_actual;
            log_info(scheduler_logger, "## %d Cambio de prioridad: %d - %d",
            dueño->pid, prio_vieja, dueño->prioridad_actual);
            reubicar_en_cmn(dueño, prio_vieja, dueño->prioridad_actual);
        }
        
        cambiar_estado(proceso, BLOCKED);

    } 
}

void syscall_mutex_unlock(t_pcb* proceso, char* nombre) {

    pthread_mutex_lock(&mutex_lista_mutex);
        t_mutex_simulado* mutex = buscar_mutex(nombre);
    pthread_mutex_unlock(&mutex_lista_mutex);

    if (mutex == NULL || mutex->proceso_dueño != proceso) {
        log_error(scheduler_logger, "(%d) intentó unlockear mutex que no le pertenece: %s",
                    proceso->pid, nombre);
        return;
    }

    log_info(scheduler_logger, "## (%d) Libera el Mutex %s", proceso->pid, nombre);


    t_pcb* siguiente = NULL;
    if (queue_is_empty(mutex->cola_espera)) {
        // Nadie esperaba → mutex queda libre
        mutex->tomado        = 0;
        mutex->proceso_dueño = NULL;

    } else {
        // Hay alguien esperando → se lo damos directamente
        siguiente = queue_pop(mutex->cola_espera);
        mutex->proceso_dueño = siguiente;
        // mutex->tomado sigue en 1, solo cambia el dueño

        log_info(scheduler_logger, "## (%d) Toma el Mutex %s", siguiente->pid, nombre);

        // BLOCKED → READY o BLOCK_SUSP → READY_SUSP

        if (siguiente->estado == SUSP_BLOCKED) {
            pasar_a_ready_suspend(siguiente);
            // sem_post(&sem_se_aniadio_memoria);
        } else {
            cambiar_estado(siguiente, READY);
            sem_post(&sem_hay_proceso_en_ready);
        }
    }

    int prio_vieja = proceso->prioridad_actual;
    proceso->prioridad_actual = recalcular_prioridad(proceso);
    if (prio_vieja != proceso->prioridad_actual) {
        log_info(scheduler_logger, "## %d Cambio de prioridad: %d - %d",
                proceso->pid, prio_vieja, proceso->prioridad_actual);
        reubicar_en_cmn(proceso, prio_vieja, proceso->prioridad_actual);
    }

    if (siguiente != NULL) {
        int prio_vieja_sig = siguiente->prioridad_actual;
        siguiente->prioridad_actual = recalcular_prioridad(siguiente);
        if (prio_vieja_sig != siguiente->prioridad_actual) {
            log_info(scheduler_logger, "## %d Cambio de prioridad: %d - %d",
                    siguiente->pid, prio_vieja_sig, siguiente->prioridad_actual);
                    reubicar_en_cmn(siguiente, prio_vieja_sig, siguiente->prioridad_actual);
        }
}
}


int recalcular_prioridad(t_pcb* proceso){
    
    int prioridad_minima = proceso -> prioridad;

    pthread_mutex_lock(&mutex_lista_mutex);
    for (int i = 0; i < list_size(lista_mutex); i++) {
        t_mutex_simulado* mutex = list_get(lista_mutex, i);
        if (mutex->proceso_dueño != proceso) continue;

        int cant = queue_size(mutex->cola_espera);
        for(int j = 0; j < cant; j++){
            t_pcb* esperando = list_get(mutex->cola_espera->elements, j);
            if(esperando->prioridad_actual < prioridad_minima){
                prioridad_minima = esperando->prioridad_actual;
            }
        }
    }
    pthread_mutex_unlock(&mutex_lista_mutex);
    return prioridad_minima;
}

void reubicar_en_cmn(t_pcb* proceso, int prio_vieja, int prio_nueva){
    if(strcmp(algoritmo_actual, "CMN") != 0) return;  // FIFO/RR: nada que hacer
    if(proceso->estado != READY)            return;  
    if(prio_vieja == prio_nueva)            return;

    int pid = proceso->pid;
    bool es_el_proceso(void* elem){
        return ((t_pcb*)elem)->pid == pid;
    }

    // Sacarlo de la cola vieja
    pthread_mutex_lock(&array_mutex_cmn[prio_vieja]);
        t_pcb* sacado = list_remove_by_condition(array_cmn[prio_vieja]->elements, es_el_proceso);
    pthread_mutex_unlock(&array_mutex_cmn[prio_vieja]);

    if(sacado == NULL){
        // no estaba donde creíamos: quizá ya lo agarró el planificador y pasó a RUNNING.
        // Mejor no forzar nada; el campo prioridad_actual ya quedó actualizado.
        return;
    }

    // Meterlo en la cola nueva
    pthread_mutex_lock(&array_mutex_cmn[prio_nueva]);
        queue_push(array_cmn[prio_nueva], sacado);
    pthread_mutex_unlock(&array_mutex_cmn[prio_nueva]);
}

int calcular_numero_colas(char** algoritmos_colas){
    
    int cantidad_colas = 0;

    while (algoritmos_colas[cantidad_colas] != NULL){
    cantidad_colas++;
    }

    return cantidad_colas;
}

// Las prioridades comienzan en 0. En CMN el rango valido es [0, cantidad_colas-1],
// definido por QUEUES_ALGORITHMS en el archivo de configuracion. Un proceso con
// prioridad fuera de rango no se debe planificar.
bool prioridad_valida(int prioridad){
    if(prioridad < 0)
        return false;
    if(algoritmo_actual != NULL && strcmp(algoritmo_actual, "CMN") == 0)
        return prioridad < cantidad_colas;
    return true;
}

void inicializar_planificadores(void){
    cola_new          = queue_create();
    cola_ready        = queue_create();
    lista_running      = list_create();
    lista_blocked      = list_create();
    cola_blocked_susp = queue_create();
    cola_ready_susp   = queue_create();
    cola_entrada_blocked = queue_create();
    
    algoritmo_actual = config_get_string_value(scheduler_config,"PLANIFICATION_ALGORITHM");  
    suspension_timeout = config_get_int_value(scheduler_config,"SUSPENSION_TIMEOUT");
    if(strcmp(algoritmo_actual, "RR") == 0){   
        quantum_ms = config_get_int_value(scheduler_config,"RR_QUANTUM"); 
    }

    else if(strcmp(algoritmo_actual,"CMN")==0){
        // Las subcolas de CMN pueden ser RR, y manejar_quantum usa quantum_ms.
        if(config_has_property(scheduler_config, "RR_QUANTUM")){
            quantum_ms = config_get_int_value(scheduler_config,"RR_QUANTUM");
        }
        flag_desalojo=config_get_string_value(scheduler_config,"QUEUE_PREEMPTION");
        algoritmos_colas=config_get_array_value(scheduler_config,"QUEUES_ALGORITHMS");
        cantidad_colas = calcular_numero_colas(algoritmos_colas);
        array_cmn       = malloc(sizeof(t_queue*)        * cantidad_colas);
        array_mutex_cmn = malloc(sizeof(pthread_mutex_t) * cantidad_colas);

        for(int i = 0; i < cantidad_colas; i++){    
            array_cmn[i]       = queue_create();
            pthread_mutex_init(&array_mutex_cmn[i], NULL); 
        }
    }
    lista_cpus = list_create();
    lista_tipos_io = list_create();
    lista_mutex = list_create();

    sem_init(&sem_hay_proceso_en_new, 0, 0);
    sem_init(&sem_cpu_libre,          0, 0); 
    sem_init(&sem_hay_proceso_en_ready, 0, 0);
    sem_init(&sem_hay_proceso_en_blocked, 0, 0);
    sem_init(&sem_se_aniadio_memoria, 0, 0);
    sem_init(&sem_gate_planificador,0,1);

    iniciar_planificador_LP();
    iniciar_planificador_MP();
    iniciar_planificador_CP();
}

void iniciar_planificador_LP(){ // lanzamos el hilo 
    pthread_t hilo_largo_plazo;
	pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, NULL);
	pthread_detach(hilo_largo_plazo);  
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
        cambiar_estado(proceso, READY);

        // Avisamos al corto plazo que hay algo nuevo en READY
        sem_post(&sem_hay_proceso_en_ready);
    }
    return NULL;
}

void iniciar_planificador_CP(void) {
    pthread_t hilo_corto_plazo;
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);
}

void* planificador_corto_plazo() {
    while (1) {

        sem_wait(&sem_hay_proceso_en_ready);

        sem_wait(&sem_cpu_libre);

        sem_wait(&sem_gate_planificador); // si hay compactacion, se bloquea aca

            t_pcb* proceso = seleccionar_proceso(algoritmo_actual);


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
            
            pthread_mutex_lock(&mutex_cpus);
                cpu->estado_ocupacion = 1; 
                cpu->pid_ejecutandose = proceso->pid;
                cpu->id_rafaga++;
            pthread_mutex_unlock(&mutex_cpus);

            char* algoritmo_cola_actual;

            if(strcmp(algoritmo_actual, "CMN") == 0){
                algoritmo_cola_actual = algoritmos_colas[proceso->prioridad_actual];
            } else {
                algoritmo_cola_actual = algoritmo_actual;
            }
            // Si es RR, lanzamos el timer del quantum en un hilo aparte
            if(strcmp(algoritmo_cola_actual, "RR") == 0){            
                pthread_t hilo_quantum;

                pthread_create(&hilo_quantum, NULL, manejar_quantum, (void *)cpu);
                pthread_detach(hilo_quantum);
            }
            // Enviamos el PID a la CPU por su socket
            t_paquete* paquete_pid = crear_paquete(PAQUETE); // 1 como op_code genérico
            agregar_a_paquete(paquete_pid, &proceso->pid, sizeof(int));
            enviar_paquete(paquete_pid, cpu->socket_cpu);
            eliminar_paquete(paquete_pid);

        sem_post(&sem_gate_planificador);

        }
    }


void iniciar_planificador_MP(){
    pthread_t hilo_medio_plazo;
    pthread_create(&hilo_medio_plazo, NULL, planificador_mediano_plazo, NULL);
    pthread_detach(hilo_medio_plazo);

    pthread_t hilo_manejar_susp_block;
    pthread_create(&hilo_manejar_susp_block, NULL,manejar_susp_ready, NULL);
    pthread_detach(hilo_manejar_susp_block); 
    }
    
void* planificador_mediano_plazo(){

    while(1){
        sem_wait(&sem_hay_proceso_en_blocked);

        pthread_mutex_lock(&mutex_entrada_blocked); 
            t_pcb* proceso = queue_pop(cola_entrada_blocked);
            proceso->cantidad_bloqueos++;
        pthread_mutex_unlock(&mutex_entrada_blocked);

        pthread_t hilo_timer;

        pthread_create(&hilo_timer, NULL, hilo_tiempo_en_blocked, (void*)proceso);
        pthread_detach(hilo_timer);
    }
        //fijarse si hay estado en block
        //si sigue en block despues de X tiempo, cambiar_estado a susp_blocked
    return NULL;
}

void* hilo_tiempo_en_blocked(void* arg){
    
    t_pcb* proceso = (t_pcb*) arg;
    int cant_bloqueos = proceso->cantidad_bloqueos;

    usleep(suspension_timeout * 1000);

    // Mientras dormíamos, el proceso pudo desbloquearse, ejecutar y finalizar
    // (finalizar_proceso hace free del PCB). Antes de tocarlo, validamos bajo
    // mutex_block que siga vivo y en lista_blocked; si salió de BLOCKED ya fue
    // removido de la lista, así que NO desreferenciamos un puntero liberado.
    bool sigue_bloqueado(void* elemento) {
        return elemento == proceso;
    }

    // El chequeo, el cambio a SUSP_BLOCKED y el envío del SUSPENDER_PROCESO van
    // todos bajo mutex_conexion_memory: si soltamos el mutex entre el cambio de
    // estado y el envío, el hilo de IO puede ver SUSP_BLOCKED, rescatar el proceso
    // y colar un DESUSPENDER que llega a memoria ANTES que nuestro SUSPENDER (el
    // mutex no es FIFO). Memoria entonces "des-suspende" un proceso todavía no
    // suspendido y lo suspende después con la CPU ejecutándolo: tabla de segmentos
    // vacía -> SEG_FAULT espurio (visto en la prueba mediano distribuida, PID 1).
    pthread_mutex_lock(&mutex_conexion_memory);

    bool debe_suspender = false;
    pthread_mutex_lock(&mutex_block);
    if(list_find(lista_blocked, sigue_bloqueado) != NULL
       && proceso->estado == BLOCKED
       && cant_bloqueos == proceso->cantidad_bloqueos){
        debe_suspender = true;
    }
    pthread_mutex_unlock(&mutex_block);

    if(debe_suspender) {
        cambiar_estado(proceso, SUSP_BLOCKED);
        //mueve los segmentos del proceso al SWAP (mismo pedido que suspender_en_memoria,
        //pero con el mutex de la conexión ya tomado)
        int pid = proceso->pid;
        t_paquete* paquete = crear_paquete(SUSPENDER_PROCESO);
        agregar_a_paquete(paquete, &pid, sizeof(int));
        enviar_paquete(paquete, conexion_memory);
        sem_wait(&sem_respuesta_km);
        eliminar_paquete(paquete);
    }
    pthread_mutex_unlock(&mutex_conexion_memory);
    return NULL;
}

void pasar_a_ready_suspend(t_pcb* proceso){
    //esta funcion es cuando termina una syscall bloqueante, o termina de usar un mutex, lo pasa a ready susp

    bool es_el_mismo_pid(void* elemento) {
        return ((t_pcb*)elemento)->pid == proceso->pid;
    }

    pthread_mutex_lock(&mutex_block_susp);
    
        t_pcb* proceso_rescatado = (t_pcb*) list_remove_by_condition(cola_blocked_susp->elements, es_el_mismo_pid);
    
    pthread_mutex_unlock(&mutex_block_susp);

    if (proceso_rescatado != NULL) {
        cambiar_estado(proceso_rescatado, SUSP_READY);
    } else {
        log_warning(scheduler_logger, "Se intentó rescatar al PID %d pero no estaba en SUSP_BLOCKED", proceso->pid);
    }

}

void* manejar_susp_ready(void* arg){
    //este hilo va a ser que va a estar a la espera de una compactacion, entrada de un memory stick o mem_free

    while(1){
        //inicia el scheduler
        sem_wait(&sem_se_aniadio_memoria); //memory stick, un exit, un MEM_FREE o una compactacion

        pthread_mutex_lock(&mutex_ready_susp);
            recorrer_cola_por_prioridad();
        pthread_mutex_unlock(&mutex_ready_susp);
        
    }
        return NULL;
}

void recorrer_cola_por_prioridad(){

    int cant = cantidad_prioridades(cola_ready_susp); //prioridad maxima

    for(int prioridad = 0; prioridad <= cant; prioridad++){
    int cantidad = queue_size(cola_ready_susp); //va cambiando porque en cada for voy sacando procesos de susp_ready 
    for(int i = 0; i < cantidad; i++){     

    t_pcb* proceso = queue_pop(cola_ready_susp);
    
    if(proceso->prioridad_actual == prioridad && entra_en_memoria(proceso)){
        desuspender_en_memoria(proceso->pid); //restaura los segmentos desde el SWAP a memoria
        cambiar_estado(proceso, READY);
        sem_post(&sem_hay_proceso_en_ready);
    } else{
        queue_push(cola_ready_susp,proceso);
    }
    }
    }
}

int cantidad_prioridades(t_queue* cola){

    int max = 0;
    int cantidad = queue_size(cola);
    for (int i = 0; i < cantidad; i++) {
        t_pcb* p = list_get(cola->elements, i);
        if (p->prioridad_actual > max) {
            max = p->prioridad_actual;
        }
    }
    return max;

}



bool entra_en_memoria(t_pcb* proceso){
    int pid=proceso->pid;
    int respuesta;
    t_paquete* paquete_pid = crear_paquete(MEMORIA_DISPONIBLE);
    agregar_a_paquete(paquete_pid,&pid,sizeof(int));
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_paquete(paquete_pid,conexion_memory);
        sem_wait(&sem_respuesta_km);
        respuesta = respuesta_km;
    pthread_mutex_unlock(&mutex_conexion_memory);
    eliminar_paquete(paquete_pid);

    
    if(respuesta==1){
        return true;
    }
    return false;

}

void suspender_en_memoria(int pid){
    t_paquete* paquete = crear_paquete(SUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_paquete(paquete, conexion_memory);
        sem_wait(&sem_respuesta_km);
    pthread_mutex_unlock(&mutex_conexion_memory);
    eliminar_paquete(paquete);
}

void desuspender_en_memoria(int pid){
    t_paquete* paquete = crear_paquete(DESUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    pthread_mutex_lock(&mutex_conexion_memory);
        enviar_paquete(paquete, conexion_memory);
        sem_wait(&sem_respuesta_km);
    pthread_mutex_unlock(&mutex_conexion_memory);
    eliminar_paquete(paquete);
}

void* manejar_quantum(void* arg) {
    t_cpu* cpu = (t_cpu*) arg;
    int pid = cpu->pid_ejecutandose;
    int ticket_esperado = cpu->id_rafaga;

    usleep(quantum_ms * 1000);
    
    pthread_mutex_lock(&mutex_cpus);
    if (cpu->estado_ocupacion == 1 && cpu->id_rafaga == ticket_esperado && pid == cpu->pid_ejecutandose) {
        
        op_code interrupcion = FIN_QUANTUM;   
        send(cpu->socket_cpu, &interrupcion, sizeof(int), 0);
    }
    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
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

pthread_mutex_t* obtener_mutex(t_estado estado){

    switch(estado){

        case NEW:
            return &mutex_new;

        case READY:
            return &mutex_ready;

        case RUNNING:
            return &mutex_running;

        case BLOCKED:
            return &mutex_block;

        case SUSP_BLOCKED:
            return &mutex_block_susp;

        case SUSP_READY:
            return &mutex_ready_susp;

        default:
            return NULL;
    }
}

void cambiar_estado(t_pcb *proceso, t_estado nuevo_estado)
{
    t_estado estado_anterior = proceso->estado;
    proceso->estado = nuevo_estado;
    if(estado_anterior==RUNNING || nuevo_estado==RUNNING){

        if(estado_anterior==RUNNING){
            t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
            pthread_mutex_lock(&mutex_running);
                remover_proceso(proceso,lista_running);
            pthread_mutex_unlock(&mutex_running);
            if(nuevo_estado==BLOCKED){
                pthread_mutex_lock(&mutex_block);
                    list_add(lista_blocked,proceso);
                pthread_mutex_unlock(&mutex_block);
                
                pthread_mutex_lock(&mutex_entrada_blocked);
                    queue_push(cola_entrada_blocked, proceso);                    
                pthread_mutex_unlock(&mutex_entrada_blocked);
                
                sem_post(&sem_hay_proceso_en_blocked);
            }
            else{ //se va a ready
                if(cola_destino == NULL){
                    pthread_mutex_lock(&array_mutex_cmn[proceso->prioridad_actual]);
                        queue_push(array_cmn[proceso->prioridad_actual],proceso);
                    pthread_mutex_unlock(&array_mutex_cmn[proceso->prioridad_actual]);

                    
                }
                else{
                    pthread_mutex_lock(&mutex_ready);
                        queue_push(cola_ready, proceso);
                    pthread_mutex_unlock(&mutex_ready);
                }
            }
        }
        else { //nuevo_estado==RUNNING
            pthread_mutex_lock(&mutex_running);
                list_add(lista_running, proceso);
            pthread_mutex_unlock(&mutex_running);
        }
    }else if(estado_anterior==BLOCKED){
            t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
            pthread_mutex_lock(&mutex_block);
                remover_proceso(proceso, lista_blocked);
            pthread_mutex_unlock(&mutex_block);

            if(cola_destino == NULL){ // blocked -> Ready CMN
                pthread_mutex_lock(&array_mutex_cmn[proceso->prioridad_actual]);
                    queue_push(array_cmn[proceso->prioridad_actual],proceso);
                pthread_mutex_unlock(&array_mutex_cmn[proceso->prioridad_actual]);
                if(flag_desalojo && strcmp(flag_desalojo,"TRUE")==0){
                    intentar_desalojar_proceso(proceso);
                }
            }
            else{// blocked -> ready o suspblock
            pthread_mutex_t* mutex= obtener_mutex(nuevo_estado);
            pthread_mutex_lock(mutex);
                queue_push(cola_destino, proceso);
            pthread_mutex_unlock(mutex);
            }
        }
    else if(estado_anterior == NEW){
        t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
        if(cola_destino == NULL){ // NEW -> Ready CMN
            pthread_mutex_lock(&array_mutex_cmn[proceso->prioridad_actual]);
                queue_push(array_cmn[proceso->prioridad_actual],proceso);
            pthread_mutex_unlock(&array_mutex_cmn[proceso->prioridad_actual]);
            if(flag_desalojo && strcmp(flag_desalojo,"TRUE")==0){
                intentar_desalojar_proceso(proceso);
            }
            }
        else{ // NEW -> READY
            pthread_mutex_lock(&mutex_ready);
                queue_push(cola_ready, proceso);
            pthread_mutex_unlock(&mutex_ready);
        }
    }else if(estado_anterior == SUSP_READY){
        t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
        if(cola_destino == NULL){ // Si estamos en CMN
            pthread_mutex_lock(&array_mutex_cmn[proceso->prioridad_actual]);
                queue_push(array_cmn[proceso->prioridad_actual], proceso);
            pthread_mutex_unlock(&array_mutex_cmn[proceso->prioridad_actual]);
            if(flag_desalojo && strcmp(flag_desalojo,"TRUE")==0){
                intentar_desalojar_proceso(proceso);
            }
        }
        else{ // Si es FIFO o RR
            pthread_mutex_t* mutex = obtener_mutex(nuevo_estado);
            pthread_mutex_lock(mutex);
                queue_push(cola_destino, proceso);
            pthread_mutex_unlock(mutex);
        }
    }
    
    else{  
        t_queue *cola_destino = obtener_cola_destino(nuevo_estado);
        if (cola_destino!= NULL){
            pthread_mutex_t* mutex= obtener_mutex(nuevo_estado);

            pthread_mutex_lock(mutex);
                queue_push(cola_destino, proceso);
            pthread_mutex_unlock(mutex);
        } else{
            perror("No se encontro cola del estado");
        }
    }

    log_info(scheduler_logger, "## (%d) Pasa del estado %s al estado %s", proceso->pid, nombre_estado(estado_anterior), nombre_estado(nuevo_estado));

    if(nuevo_estado == SUSP_READY){
        // El proceso ya está encolado en cola_ready_susp: despertamos al PMP para
        // que reevalúe si entra en memoria (puede haber memoria libre aunque no
        // haya ocurrido un exit/MEM_FREE/compactación). Sin esto, los procesos que
        // llegan a SUSP_READY se quedan esperando un evento de memoria que no llega.
        sem_post(&sem_se_aniadio_memoria);
    }
}

/* RUNNING -> READY para el caso de desalojo por compactación. A diferencia de
   cambiar_estado, los procesos desalojados por compactación se colocan,
   excepcionalmente, al PRINCIPIO de la cola de READY (consigna: Desalojo por
   compactación). Contempla FIFO/RR (cola_ready) y CMN (array_cmn). */
void desalojar_a_ready_frente(t_pcb* proceso){
    t_estado estado_anterior = proceso->estado;
    proceso->estado = READY;

    pthread_mutex_lock(&mutex_running);
        remover_proceso(proceso, lista_running);
    pthread_mutex_unlock(&mutex_running);

    if(strcmp(algoritmo_actual, "CMN") == 0){
        pthread_mutex_lock(&array_mutex_cmn[proceso->prioridad_actual]);
            list_add_in_index(array_cmn[proceso->prioridad_actual]->elements, 0, proceso);
        pthread_mutex_unlock(&array_mutex_cmn[proceso->prioridad_actual]);
    } else {
        pthread_mutex_lock(&mutex_ready);
            list_add_in_index(cola_ready->elements, 0, proceso);
        pthread_mutex_unlock(&mutex_ready);
    }

    log_info(scheduler_logger, "## (%d) Pasa del estado %s al estado %s",
        proceso->pid, nombre_estado(estado_anterior), nombre_estado(READY));
}




void intentar_desalojar_proceso(t_pcb* proceso_nuevo){
    pthread_mutex_lock(&mutex_cpus);
        t_list* cpus_ocupadas = list_filter(lista_cpus, cpu_ocupada);
        t_cpu* cpu_victima = buscar_cpu_menos_prioritaria(cpus_ocupadas);
    pthread_mutex_unlock(&mutex_cpus);
    if(cpu_victima == NULL){
        list_destroy(cpus_ocupadas);
        return;
    }
    t_pcb* proceso_corriendo = buscar_proceso_por_pid(cpu_victima->pid_ejecutandose);

    if(proceso_corriendo == NULL){
        list_destroy(cpus_ocupadas);
        return;
    }

    if(proceso_nuevo->prioridad_actual < proceso_corriendo->prioridad_actual){
        // Guardamos quién dispara el desalojo para completar el log cuando la CPU responda.
        cpu_victima->pid_desalojante = proceso_nuevo->pid;
        cpu_victima->prioridad_desalojante = proceso_nuevo->prioridad_actual;

        op_code interrupcion = DESALOJO_PRIORIDAD;
        send(cpu_victima->socket_cpu, &interrupcion, sizeof(int), 0);
    }

    list_destroy(cpus_ocupadas);
    
}

t_cpu* buscar_cpu_menos_prioritaria(t_list* cpus_ocupadas) {
    t_cpu* cpu_victima = NULL;
    int    min_prio    = -1; 

    for (int i = 0; i < list_size(cpus_ocupadas); i++) {
        t_cpu* cpu = list_get(cpus_ocupadas, i); //agarra la cpu
        t_pcb* proc = buscar_proceso_por_pid(cpu->pid_ejecutandose); //agarra el pid de su proceso
        if (proc == NULL) continue;

        if (proc->prioridad_actual > min_prio) { //si su prioridad es mayor a la mayor hasta el momento, pasa a ser la cpu victima
            min_prio   = proc->prioridad_actual;
            cpu_victima = cpu;
        }
    }
    return cpu_victima; 
}

bool cpu_ocupada(void* elemento){
    t_cpu* cpu = (t_cpu*) elemento;
    return cpu->estado_ocupacion == 1;
}


t_queue *obtener_cola_destino(t_estado estado)
{
    switch (estado)
    {
    case READY:
    if (strcmp(algoritmo_actual,"CMN")==0){
        return NULL;
    }
        return cola_ready;
    
    case SUSP_BLOCKED:
        return cola_blocked_susp;
    case SUSP_READY:
        return cola_ready_susp;

    default:
        return NULL;
    }
}


t_pcb* seleccionar_proceso(char* algoritmo) 
{

    if(strcmp(algoritmo, "FIFO") == 0 || strcmp(algoritmo, "RR") == 0){
        pthread_mutex_lock(&mutex_ready);
        t_pcb* proceso_obtenido = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_ready);
        return proceso_obtenido;
    }
    else if(strcmp(algoritmo, "CMN") == 0){  
        return seleccionar_proceso_cmn();
    }

    else {
        log_error(scheduler_logger, "NO SE ENCONTRO ALGORITMO");
    }
    return NULL;
}

// En los algoritmos de FIFO y RR la prioridad no tendrá injerencia alguna, mientras que en el algoritmo de Colas Multinivel, al momento de llegar un Proceso, y si el desalojo entre colas está habilitado, se deberá validar si se encuentra ejecutando un Proceso con menor prioridad. En caso de que así sea, se deberá desalojar al Proceso menos prioritario para darle lugar al más prioritario que acaba de llegar.

t_pcb* seleccionar_proceso_cmn(){

    
    for(int i = 0; i < cantidad_colas; i ++){
        
        pthread_mutex_lock(&array_mutex_cmn[i]);
            if(!queue_is_empty(array_cmn[i])) {
                t_pcb* proceso_obtenido = queue_pop(array_cmn[i]);
                pthread_mutex_unlock(&array_mutex_cmn[i]);
                return proceso_obtenido; 
            }
        pthread_mutex_unlock(&array_mutex_cmn[i]);
        
    }

    return NULL;
}


t_cpu* obtener_cpu_libre(){	
	bool encontrar_cpu_libre(void* cpu){
		t_cpu* cpu_libre = (t_cpu*) cpu;
		return cpu_libre->estado_ocupacion == 0;
	}

	return list_find(lista_cpus, encontrar_cpu_libre);
}

void manejar_io(t_pcb* proceso, char* tipo_io, uint32_t arg1, uint32_t arg2) {
    // El log "Solicitó syscall" ya lo emite el case de atender_cpu antes de llamar acá.
    cambiar_estado(proceso, BLOCKED);

    // 1. Buscar si existe el mostrador de este tipo
    bool mismo_tipo(void* elemento) {
        return strcmp(((t_io_manager*)elemento)->tipo, tipo_io) == 0;
    }
    
    pthread_mutex_lock(&mutex_lista_tipos);
    t_io_manager* manager = list_find(lista_tipos_io, mismo_tipo);
    

    if (manager == NULL) {
        log_warning(scheduler_logger, "Aún no hay IO de tipo %s. Creando mostrador de espera...", tipo_io);
        manager = malloc(sizeof(t_io_manager));
        manager->tipo = strdup(tipo_io);
        manager->cola_espera = queue_create();
        sem_init(&manager->sem_peticiones, 0, 0);
        pthread_mutex_init(&manager->mutex_cola, NULL);
        list_add(lista_tipos_io, manager);
    }
    pthread_mutex_unlock(&mutex_lista_tipos);


    t_args_io* peticion = malloc(sizeof(t_args_io));
    peticion->proceso = proceso;
    peticion->arg1    = arg1;
    peticion->arg2    = arg2;

    
    pthread_mutex_lock(&manager->mutex_cola);
        queue_push(manager->cola_espera, peticion);
    pthread_mutex_unlock(&manager->mutex_cola);

    sem_post(&manager->sem_peticiones);
}

t_pcb* buscar_proceso_por_pid(int pid) {
    bool el_proceso(void* elemento) {
        return ((t_pcb*)elemento)->pid == pid;
    }
    pthread_mutex_lock(&mutex_running);
        t_pcb* resultado = list_find(lista_running, el_proceso);
    pthread_mutex_unlock(&mutex_running);
    return resultado;
}

void finalizar_proceso(t_pcb* proceso_a_terminar){
    pthread_mutex_lock(&mutex_running);
        remover_proceso(proceso_a_terminar,lista_running);
    pthread_mutex_unlock(&mutex_running);

    free(proceso_a_terminar->path_instrucciones);
    free(proceso_a_terminar);
    sem_post(&sem_se_aniadio_memoria);
}

static void log_y_liberar_pcb_bsod(t_pcb* proceso){
    if(proceso == NULL) return;
    log_info(scheduler_logger,"## (%d) finalizó su ejecución con motivo de BSOD", proceso->pid);
    free(proceso->path_instrucciones);
    free(proceso);
}

static void vaciar_cola_bsod(t_queue* cola, pthread_mutex_t* mutex){
    if(cola == NULL) return;
    pthread_mutex_lock(mutex);
        while(!queue_is_empty(cola)){
            log_y_liberar_pcb_bsod(queue_pop(cola));
        }
    pthread_mutex_unlock(mutex);
}

static void vaciar_lista_bsod(t_list* lista, pthread_mutex_t* mutex){
    if(lista == NULL) return;
    pthread_mutex_lock(mutex);
        while(!list_is_empty(lista)){
            log_y_liberar_pcb_bsod(list_remove(lista, 0));
        }
    pthread_mutex_unlock(mutex);
}

// Ante un BSOD se deben finalizar TODOS los procesos, sin importar su estado
// (NEW, READY, RUNNING, BLOCKED, SUSP. BLOCKED y SUSP. READY).
void finalizar_todos_los_procesos_bsod(){
    
    //para RUNNING
    pthread_mutex_lock(&mutex_cpus);
        t_list* cpus_ocupadas = list_filter(lista_cpus, cpu_ocupada);
    pthread_mutex_unlock(&mutex_cpus);

    for(int i = 0; i < list_size(cpus_ocupadas); i++){
        t_cpu* cpu = list_get(cpus_ocupadas, i);
        t_pcb* proceso = buscar_proceso_por_pid(cpu->pid_ejecutandose);
        desalojar_cpu(cpu);
        if(proceso != NULL){
            log_info(scheduler_logger,"## (%d) finalizó su ejecución con motivo de BSOD", proceso->pid);
            finalizar_proceso(proceso);
        }
    }
    list_destroy(cpus_ocupadas);

    // Para el resto de las colas 
    vaciar_cola_bsod(cola_new, &mutex_new);

    vaciar_cola_bsod(cola_ready, &mutex_ready);
    if(array_cmn != NULL){
        for(int i = 0; i < cantidad_colas; i++){
            vaciar_cola_bsod(array_cmn[i], &array_mutex_cmn[i]);
        }
    }

    vaciar_lista_bsod(lista_blocked, &mutex_block);
    vaciar_cola_bsod(cola_entrada_blocked, &mutex_entrada_blocked);
    vaciar_cola_bsod(cola_blocked_susp, &mutex_block_susp);
    vaciar_cola_bsod(cola_ready_susp, &mutex_ready_susp);
}

void remover_proceso(t_pcb* proceso_a_remover, t_list* lista){
    
        int pid_a_remover = proceso_a_remover->pid;
        bool es_mismo_proceso_por_pid(void* elem) {
            return ((t_pcb*)elem)->pid == pid_a_remover;
        }
        list_remove_by_condition(lista, es_mismo_proceso_por_pid);
    
}


