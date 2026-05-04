#include <utils/hello.h>
#include <utils/conexion.h>

typedef enum {
    NOOP,

    // Instrucciones de registros / aritmética
    SET,
    SUM,
    SUB,
    JNZ,

    // Instrucciones de memoria
    MOV_IN,
    MOV_OUT,
    COPY_MEM,

    // Syscalls / instrucciones que CPU devuelve al Scheduler
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_FREE,
    SLEEP,
    STDIN,
    STDOUT,
    INIT_PROC,
    EXIT,

    // Para errores o instrucciones no reconocidas
    DESCONOCIDA
} t_instruccion_cpu;

extern t_logger* logger_cpu;

void actualizarContexto(t_contextoEjecucion* contexto);




int esperar_procesos_del_scheduler(int socket);
t_contextoEjecucion* solicitar_contexto(int socket, int pid);
void ejecutar_ciclo_instruccion(t_contextoEjecucion* contexto, int socket_memory,int socket_scheduler);
char* fetch(t_contextoEjecucion* contexto, int socket_memory);
void decode_y_execute(t_contextoEjecucion* contexto, char* instruccion);
bool check_interrupt(int socket);
void finalizar_cpu(void);


void t_instruccion_cpu obtener_tipo_instruccion(char* operacion);
