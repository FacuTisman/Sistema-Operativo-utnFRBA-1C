#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_


#include <stdlib.h>
#include <stdio.h>
#include<commons/log.h>
#include<commons/string.h>
#include<commons/config.h>
#include <stdint.h>
#include<readline/readline.h>
/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/

//CPU

typedef struct {
    uint8_t AX;
    uint8_t BX;
    uint8_t CX;
    uint8_t DX;
    uint32_t EAX;
    uint32_t EBX;
    uint32_t ECX;
    uint32_t EDX;
    uint32_t SI;
    uint32_t DI;
}t_registrosCpu;

typedef struct {
    int pid;
    uint32_t PC;
    t_registrosCpu registros;
    t_list* tabla_segmentos; // lista de t_segmento*(pagina 14- contexto de ejecucion)
} t_contextoEjecucion;

typedef struct {
    int id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento;



typedef enum{
	NEW,
	READY,
	RUNNING,
	BLOCKED,
	SUSP_BLOCKED,
	SUSP_READY
}t_estado;

//MEMORY STICK

typedef struct {
    int id;
    int socket;
    uint32_t tamanio;
    uint32_t offset_base;
    char* puerto;
    char* ip;
}t_memory_stick;

void saludar(char* quien);


t_log* iniciar_logger(char* , char*);
t_config* iniciar_config(void);
void leer_consola(t_log*);
void paquete(int);
void terminar_programa(int, t_log*, t_config*);
void enviar_contexto(t_contextoEjecucion*,int);
t_contextoEjecucion* recibir_contexto(int);
t_contextoEjecucion* recibir_contexto_sin_opcode(int);
//void iterator(char*);
void enviar_info_memory_stick(t_memory_stick* memory_stick, int socket);
t_memory_stick* recibir_info_memory_stick(int socket);
#endif
