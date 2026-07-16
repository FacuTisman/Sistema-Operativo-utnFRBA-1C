#ifndef KERNELMEMORY_SCHEDULER_H
#define KERNELMEMORY_SCHEDULER_H

#include "inicializador.h"
extern pthread_mutex_t mutex_huecos_libres;

void* atender_scheduler(void* scoket);
int crear_segmento(int pid, int id_segmento,uint32_t tamanio,int socket_scheduler);
t_contextoEjecucion* crear_contexto_vacio(int pid_nuevo);
void eliminar_segmento(int pid, int id_segmento);
bool mismo_seg(void* elemento);
t_stick_km* buscar_stick(uint32_t dir_fisica);
uint32_t tamanio_memoria_libre();
t_hueco_libre* seleccionar_hueco(uint32_t tamanio);
bool traducir_direccion_km(int pid, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica);
bool leer_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido);
bool escribir_dato(uint32_t dir_fisica, uint32_t tamanio, void* contenido);
bool comparar_por_base(void* segmento1, void* segmento2);
void compactar();
void mover_segmento(t_segmento* segmento, uint32_t nueva_base, uint32_t tamanioMemoriaLibre);
void ocupar_hueco(t_hueco_libre* hueco, uint32_t tamanio);
void marcar_hueco_libre(uint32_t base, uint32_t tamanio);
int suspender_proceso(int pid);
int desuspender_proceso(int pid);
bool proceso_entra_sin_compactar(int pid);
bool escribir_dato_suspendido(t_proceso* proceso, uint32_t dir_logica, uint32_t tamanio, void* contenido);
bool leer_dato_suspendido(t_proceso* proceso, uint32_t dir_logica, uint32_t tamanio, void* contenido);

#endif

