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


typedef enum
{
	ESO
}t_modulo;

typedef enum
{
	MENSAJE,
	PAQUETE,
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

	//CPU A MEMORY
	OBTENER_INSTRUCCION,
	OBTENER_CONTEXTO,
	ACTUALIZAR_CONTEXTO,
	LEER_MEMORIA, 
    ESCRIBIR_MEMORIA,

	//INTERRUPCIONES
	FIN_QUANTUM,
	DESALOJO_PRIORIDAD,
	COMPACTACION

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
	//t_modulo codigo_modulo;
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
int recibir_interrupcion(int socket_cliente);
int iniciar_servidor(t_log *,char*,char*);
int esperar_cliente(int,t_log *,char*);
t_list* recibir_paquete(int);
void recibir_mensaje(int,t_log *);
int recibir_operacion(int);

#endif /* CONEXION_H_ */
