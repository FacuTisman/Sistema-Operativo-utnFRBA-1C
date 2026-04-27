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

void *atender_cliente(void* socket);
int asignar_pid();
void crear_proceso(char*);
void enviar_contexto(int, char*);
