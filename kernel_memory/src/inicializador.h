#ifndef KERNEL_MEMORY_H_
#define KERNEL_MEMORY_H_

#include <utils/hello.h>
#include <utils/conexion.h>
#include <pthread.h>

//variable globales
extern t_config* memory_config;
extern t_log* memory_logger;
extern char* archivo_config;
extern int contador_ms;


//Listas
extern t_list* lista_procesos;
extern t_list* lista_memory_stick;
extern t_list* lista_huecos_libres; 
extern t_list* lista_cpus;

//configuracion
extern char* PUERTO_ESCUCHA;
extern char* LOG_LEVEL;
extern char* SCRIPTS_BASEPATH;
extern int SEGMENT_MAX_SIZE;
extern char* ALLOCATION_STRATEGY;
extern int COMPACTION_DELAY;
extern int INSTRUCTION_DELAY;

//semaforos
extern pthread_mutex_t mutex_lista_ms;
extern pthread_mutex_t mutex_lista_cpus;
extern pthread_mutex_t  mutex_procesos;

//socket
extern int server_kernel_memory;
extern int socket_scheduler_global;


typedef struct{
    int id_segmento;
    uint32_t tamanio;
    int* bloques;      // nº de bloques de SWAP asignados a este segmento
    int cant_bloques;
} t_segmento_swap;

typedef struct{
    int pid;
    char* path_instrucciones;
    t_contextoEjecucion* contexto;
    t_list* segmentos_suspendidos; // lista de t_segmento_swap* (vacía si no está suspendido)
} t_proceso;

typedef struct {
    uint32_t base;
    uint32_t tamanio;
    int id_stick;
} t_hueco_libre;

// Wrapper local del Kernel Memory sobre t_memory_stick. Suma las primitivas de
// sincronización para replicar el patrón del scheduler: el hilo atender_memory_stick
// es el único lector del socket y entrega la respuesta al requester vía semáforo.
typedef struct {
    t_memory_stick* info;      // id, socket, tamanio, offset_base, ip, puerto
    pthread_mutex_t mutex;     // serializa cada round-trip request->response de este stick
    sem_t sem_respuesta;       // el requester espera acá; el hilo lector lo postea
    t_list* respuesta;         // paquete de MEMORIA_LEIDA; NULL en escritura
    bool conectado;            // false tras desconexión, para que el requester falle
} t_stick_km;

void incializar_logs();
void incializar_config();
void *atender_cliente(void* socket);
t_contextoEjecucion* crear_contexto_vacio(int);
void* atender_cpu(void*);
void* atender_scheduler(void*);
char* obtener_instruccion(char*, int);
t_proceso* buscar_proceso(int);
void buscar_instruccion(int);
void obtener_contexto(int);
void actualizar_contexto(int);

#endif