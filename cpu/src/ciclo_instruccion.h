#include <utils/hello.h>
#include <utils/conexion.h>





t_contextoEjecucion* actualizarContexto();




void esperar_procesos_del_scheduler(int socket);
t_contextoEjecucion* solicitar_contexto(int socket);
void ejecutar_ciclo_instruccion(t_contextoEjecucion* contexto);
char* fetch(t_contextoEjecucion* contexto);
void decode_y_execute(t_contextoEjecucion* contexto, char* instruccion);
bool check_interrupt(int pid);
void finalizar_cpu(void);