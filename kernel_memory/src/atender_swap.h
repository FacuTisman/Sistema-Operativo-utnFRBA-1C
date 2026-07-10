#ifndef ATENDER_SWAP_H
#define ATENDER_SWAP_H

#include "inicializador.h"

extern int socket_swap;
extern int swap_tamanio_total;
extern int swap_block_size;
extern pthread_mutex_t mutex_swap;

void* atender_swap(void* arg);
void escribir_bloque_swap(int num_bloque, void* contenido);
void* leer_bloque_swap(int num_bloque);

#endif
