#ifndef CONEXION_H_
#define CONEXION_H_

#include<stdio.h>
#include<stdlib.h>
#include<sys/socket.h>
#include<unistd.h>
#include<netdb.h>
#include<commons/log.h>
#include<commons/collections/list.h>
#include<string.h>
#include<assert.h>
#include <pthread.h>
#include <semaphore.h>

// [FASE0-DBG] Helper temporal de diagnóstico. Loguea a stderr con timestamp (ms) y flush.
// Se ve en la ventana tmux de cada módulo. Grepeable por "[FASE0-DBG". QUITAR al terminar.
void fase0_dbg(const char* fmt, ...);
typedef enum
{
	CONECTADO,
	MENSAJE,
	PAQUETE,
	CONTEXTO,
	//modulos
	KERNEL_SCHEDULER,
	KERNEL_MEMORY,
	MEMORY_STICK,
	CPU,
	IO,
	SWAP,
	//operaciones

	//SCHEDULER A MEMORY
	CREAR_PROCESO,
	CREAR_SEGMENTO,
	ELIMINAR_SEGMENTO,
	MEMORIA_DISPONIBLE,
	LEER_DATO,
	ESCRIBIR_DATO,
	SOLICITAR_COMPACTACION,

	//CPU A MEMORY
	OBTENER_INSTRUCCION,
	OBTENER_CONTEXTO,
	ACTUALIZAR_CONTEXTO,
	LEER_MEMORIA, 
    ESCRIBIR_MEMORIA,

	//MEMORY A SCHEDULER
	COMPACTACION_FINALIZADA,
	RESPUESTA_MEMORIA_DISPONIBLE,
	AGREGO_MEMORIA,
	BSOD,
	RESPUESTA_CREAR_SEGMENTO,
	RESPUESTA_ELIMINAR_SEGMENTO,
	//CPU A SCHEDULER
	SYSCALL_IO_SLEEP,
	SYSCALL_IO_STDIN,
	SYSCALL_IO_STDOUT,
	SYSCALL_MUTEX_CREATE,
	SYSCALL_MUTEX_LOCK,
	SYSCALL_MUTEX_UNLOCK,
	SYSCALL_MEM_ALLOC,
	SYSCALL_MEM_FREE,
	SYSCALL_INIT_PROC,
	SYSCALL_EXIT,
	SEG_FAULT,

	//CPU A MEMORY STICK
	CPU_LEER_MEMORIA,
	CPU_ESCRIBIR_MEMORIA,
	CPU_COPIAR_MEMORIA,

	//MEMORY STICK A CPU O KERNEL MEMORY
	MEMORIA_LEIDA,
	MEMORIA_ESCRITA,

	//KERNEL MEMORY A MEMORY STICK

	KERNEL_LEER_MEMORIA,
	KERNEL_ESCRIBIR_MEMORIA,
	OFFSET_MEMORY_STICK,

	//KERNEL MEMORY A CPU
	CONEXION_MS,
	//IO A SCHEDULER
	FIN_IO,
	//SCHEDULER A IO
	IO_REQUEST,
	
	//KERNEL MEMORY A SWAP
	ESCRIBIR_BLOQUE,
	LEER_BLOQUE,

	//SWAP A KERNEL MEMORY
	SWAP_ESCRITA, //respuesta a ESCRIBIR_BLOQUE
	SWAP_LEIDA,  //respuesta a LEER_BLOQUE
	
	//INTERRUPCIONES
	FIN_QUANTUM,
	DESALOJO_PRIORIDAD,
	COMPACTACION,

	//SCHEDULER A MEMORY (mediano plazo)
	SUSPENDER_PROCESO,
	DESUSPENDER_PROCESO,

	//MEMORY A SCHEDULER (mediano plazo)
	RESPUESTA_SUSPENDER,
	RESPUESTA_DESUSPENDER

}op_code;


typedef struct
{
	int size;
	void* stream;
} t_buffer;

typedef struct
{
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;


//PARTE CLIENTE

int crear_conexion(char* ip, char* puerto, int handshake);
void enviar_mensaje(int cod_op, char* mensaje, int socket_cliente);
t_paquete* crear_paquete(int operacion);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void liberar_conexion(int socket_cliente);
void eliminar_paquete(t_paquete* paquete);


//PARTE SERVIDOR
void* recibir_buffer(int*, int);
void check(int , t_log *, char*, int, struct addrinfo *);
void iterator(char*, t_log*);
int iniciar_servidor(t_log *,char*,char*);
int esperar_cliente(int,t_log *,char*);
t_list* recibir_paquete(int);
void recibir_mensaje(int,t_log *);
int recibir_operacion(int);
void enviar_id(int,int);
int recibir_id(int);
char* recibir_string(int);
int recibir_int(int);

#endif /* CONEXION_H_ */
