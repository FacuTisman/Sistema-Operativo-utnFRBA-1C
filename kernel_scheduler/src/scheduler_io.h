#ifndef SCHEDULER_IO_
#define SCHEDULER_IO_

#include "inicial.h"
#include "planificador.h"

void* hilo_atender_io(void* arg);
void procesar_stdin(t_args_io* peticion, int socket_io);
void procesar_sleep(t_args_io* peticion, int socket_io);
void procesar_stdout(t_args_io* peticion, int socket_io);
#endif

