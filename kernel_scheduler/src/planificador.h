// planificador.h
#ifndef PLANIFICADOR_H
#define PLANIFICADOR_H

#include "inicial.h"
#include <pthread.h>
#include <semaphore.h>
#include <commons/collections/queue.h>
#include <commons/collections/list.h>


extern t_queue* cola_new;
extern t_queue* cola_ready;
extern t_list* lista_running;
extern t_list* lista_blocked;
extern t_queue* cola_blocked_susp;
extern t_queue* cola_ready_susp;
extern t_queue **array_cmn;
extern t_queue* cola_entrada_blocked;

extern pthread_mutex_t mutex_conexion_memory;
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_ready_susp;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_block_susp;
extern pthread_mutex_t mutex_running;
extern pthread_mutex_t* array_mutex_cmn;
extern pthread_mutex_t mutex_entrada_blocked;

extern pthread_mutex_t mutex_lista_mutex;
extern pthread_mutex_t mutex_cpus;

extern sem_t sem_hay_proceso_en_new;
extern sem_t sem_cpu_libre;
extern sem_t sem_hay_proceso_en_blocked;
extern sem_t sem_hay_proceso_en_ready_susp;
extern sem_t sem_se_aniadio_memoria;
extern sem_t sem_gate_planificador;

extern t_list* lista_cpus;


extern sem_t sem_hay_proceso_en_ready;
extern char* algoritmo_actual;      
extern char* flag_desalojo;  
extern int quantum_ms;
extern int cantidad_colas;
extern int suspension_timeout;

extern t_list* lista_tipos_io;
extern pthread_mutex_t mutex_lista_tipos;

void manejar_io(t_pcb* proceso, char* tipo_io, uint32_t arg1, uint32_t arg2);
void* hilo_atender_io(void* arg);
int calcular_numero_colas(char**);
bool prioridad_valida(int prioridad);
void* planificador_corto_plazo();
t_pcb* seleccionar_proceso(char* algoritmo);
t_cpu* obtener_cpu_libre(void);
void cambiar_estado(t_pcb*, t_estado);
void desalojar_a_ready_frente(t_pcb* proceso);
t_queue* obtener_cola_destino(t_estado);
char* nombre_estado(t_estado);
void* planificador_largo_plazo();
void* planificador_mediano_plazo();
void* hilo_tiempo_en_blocked(void*);
bool entra_en_memoria(t_pcb* proceso);
void suspender_en_memoria(int pid);
void desuspender_en_memoria(int pid);
void recorrer_cola_por_prioridad();
int cantidad_prioridades(t_queue* cola);
void inicializar_planificadores(void);
void* manejar_susp_ready(void*);
void pasar_a_ready_suspend(t_pcb*);
void* manejar_quantum(void* socket);
void intentar_desalojo_cmn(t_pcb* recien_llegado);
t_pcb* seleccionar_proceso_cmn(); //falta uno que eliga la cola
int recalcular_prioridad(t_pcb* proceso);
void reubicar_en_cmn(t_pcb* proceso, int prio_vieja, int prio_nueva);
t_cpu* buscar_cpu_menos_prioritaria(t_list* cpus_ocupadas);

void iniciar_planificador_LP();
void iniciar_planificador_MP();
void iniciar_planificador_CP();

//ESTRUCTURAS PARA SYSCALLS
    // Estructura para pasarle datos al hilo de IO

typedef struct {
    t_pcb* proceso;
    uint32_t arg1; 
    uint32_t arg2;
} t_args_io;

typedef struct {
    char* tipo;                    // Ej: "SLEEP"
    t_queue* cola_espera;          // Fila única
    sem_t sem_peticiones;          // Semáforo contador
    pthread_mutex_t mutex_cola;    // Protege la fila
} t_io_manager;

typedef struct {
    int socket_io;
    char* tipo;
    t_io_manager* manager_tipo;    //van a haber 3 managers, 1 para SLEEP, 1 para STDIN y otro para STDOUT
} t_io;
typedef struct {
    char*    nombre;          // "mutex_archivo", "mutex_1", etc.
    int      tomado;          // 0 = libre, 1 = tomado
    t_pcb*   proceso_dueño;   // quién lo tiene tomado ahora (herencia de prioridades)
    t_queue* cola_espera;     // procesos bloqueados esperando este mutex
} t_mutex_simulado;

//     typedef struct {
//     t_pcb* proceso;
//     int    timeout_ms;
// } t_args_suspension; 

extern t_list*          lista_mutex;
extern pthread_mutex_t  mutex_lista_mutex; // para proteger la lista

void syscall_mutex_create(char* nombre);
void syscall_mutex_lock(t_pcb* proceso, char* nombre);
void syscall_mutex_unlock(t_pcb* proceso, char* nombre);
t_pcb* buscar_proceso_por_pid(int);
void remover_proceso(t_pcb*,t_list*);
void finalizar_proceso(t_pcb* proceso);
void finalizar_todos_los_procesos_bsod();
bool comparar_nombre_mutex();
bool mayor_prioridad(void* elemento1, void* elemento2);
void intentar_desalojar_proceso(t_pcb* proceso_corriendo);
bool cpu_ocupada(void* cpu);
#endif
