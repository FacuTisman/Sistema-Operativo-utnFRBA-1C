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



extern t_log* logger_cpu;
extern t_list* lista_memory_sticks;
extern pthread_mutex_t mutex_lista_ms;
extern uint32_t tamanio_segmento_max;
extern bool seguir_ejecutando;
extern bool fue_exit;
extern bool interrupcion_pendiente;

void actualizarContexto(t_contextoEjecucion* contexto, int socket);




int esperar_procesos_del_scheduler(int socket);
t_contextoEjecucion* solicitar_contexto(int socket, int pid);
void ejecutar_ciclo_instruccion(t_contextoEjecucion* contexto,int pid, int socket_memory,int socket_scheduler);
void destruir_contexto(t_contextoEjecucion* contexto);
char* fetch(t_contextoEjecucion* contexto, int socket_memory);
void decode_y_execute(t_contextoEjecucion* contexto, char* instruccion,int pid, int socket_memory,int socket_scheduler);
int check_interrupt(int socket);
void finalizar_cpu(void);
void enviar_a_scheduler(int pid, op_code, int socket);
t_instruccion_cpu obtener_tipo_instruccion(char* operacion);
uint32_t obtener_registro(t_contextoEjecucion* contexto, const char* registro);
uint32_t obtener_tamanio_registro(const char*);
void asignar_registro(t_contextoEjecucion* contexto, const char* registro, uint32_t valor);
void mandar_syscall(int socket, t_paquete*);
void finalizar_syscall_bloqueante(t_contextoEjecucion*, bool*, bool*);
bool traducir_direccion_mmu(t_contextoEjecucion* contexto, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica);
t_memory_stick* buscar_stick_por_dir(uint32_t dir_fisica);
void* leer_de_sticks_responsables(uint32_t dir_fisica, uint32_t tam_registro);
bool escribir_en_sticks_responsables(uint32_t dir_fisica, uint32_t tam_registro, void* valor_a_escribir);