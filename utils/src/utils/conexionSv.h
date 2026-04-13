#ifndef CONEXIONSV_H_
#define CONEXIONSV_H_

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
 	MENSAJE,
 	PAQUETE
 }op_code;


//extern t_log* logger;

void* recibir_buffer(int*, int);

int iniciar_servidor(t_log *,char*,char*);
int esperar_cliente(int,t_log *,char*);
t_list* recibir_paquete(int);
void recibir_mensaje(int,t_log *);
int recibir_operacion(int);
int check(int, t_log *)


#endif /* CONEXIONSV_H_ */
