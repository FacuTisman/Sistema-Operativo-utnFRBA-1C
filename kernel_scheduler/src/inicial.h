#ifndef KERNEL_SCHEDULER_H_
#define KERNEL_SCHEDULER_H_
#include <utils/hello.h>
#include <utils/conexion.h>
#include <pthread.h>
#include <semaphore.h>

/*HAY QUE VER SI HAY ALGUNA MANERA DE NO REALIZAR UN ARCHIVO INICIALIZADOR POR CADA MODULO*/
extern t_log*    scheduler_logger;
extern t_config* scheduler_config;
extern int server_kernel_scheduler;
extern int contador;
extern pthread_mutex_t lock_contador;
extern int conexion_memory;
extern char* ip_memory;
extern char* puerto_escucha;
extern char* archivo_config;
extern char* puerto_kernel_memory;

//atendedor de km
extern sem_t sem_respuesta_km;
extern int respuesta_km;
extern void* dato_leido_km;
extern sem_t sem_compactacion;
extern sem_t respuesta_compactacion_cpu;

typedef struct{
	int pid;
	t_estado estado;
	int prioridad;
    int prioridad_actual;
	int socket_cpu;
	char* path_instrucciones; //achivo de pseudocodigo
    int cantidad_bloqueos;
}t_pcb;

typedef struct 
{
    int socket_cpu;
    int pid_ejecutandose; // -1 no se ejecuta nada
    int estado_ocupacion; // 1 ocupada, 0 desocupada
    int id_rafaga; //SI ES RR, VEMOS EL ID DE LA RAFAGA PARA SABER SI HAY QUE BLOQUEARLO POR FIN DE QUANTUM O NO
    int pid_desalojante; //PID del proceso que dispara el desalojo por cola más prioritaria
    int prioridad_desalojante; //prioridad (actual) de ese proceso, para el log de desalojo
}t_cpu;

void *atender_cliente(void* socket);
int asignar_pid();
void crear_proceso(char*, int);
void enviar_pid_y_path(int, char*);
void inicializar_atencion_memory(int conexion);
void* atender_memory(void* socket);


#endif