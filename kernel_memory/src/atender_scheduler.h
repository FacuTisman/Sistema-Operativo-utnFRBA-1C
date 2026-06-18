#ifndef KERNELMEMORY_SCHEDULER_H
#define KERNELMEMORY_SCHEDULER_H

#include "inicializador.h"

void* atender_scheduler(void* scoket);
int crear_segmento(int pid, int id_segmento,uint32_t tamanio,int socket_scheduler);
t_contextoEjecucion* crear_contexto_vacio(int pid_nuevo);
void eliminar_segmento(int pid, int id_segmento);
bool mismo_seg(void* elemento);
t_memory_stick* buscar_stick(uint32_t dir_fisica);
uint32_t tamanioMemoriaLibre();
t_hueco_libre* seleccionar_hueco(uint32_t tamanio);
void leer_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido);
void escribir_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido);


#endif

