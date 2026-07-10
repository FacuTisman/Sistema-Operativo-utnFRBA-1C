#include "atender_swap.h"

int socket_swap = -1;
int swap_tamanio_total;
int swap_block_size;
pthread_mutex_t mutex_swap = PTHREAD_MUTEX_INITIALIZER;

void* atender_swap(void* arg){
    socket_swap = *(int*) arg;
    free(arg);

    while(1){
        int cod_op = recibir_operacion(socket_swap);
        //detecto la desconexion
        if(cod_op == -1){
            log_error(memory_logger, "Modulo SWAP desconectado");
            socket_swap = -1;
            break;
        }
    }

    return NULL;
}

void escribir_bloque_swap(int num_bloque, void* contenido){
    pthread_mutex_lock(&mutex_swap);

    t_paquete* paquete = crear_paquete(ESCRIBIR_BLOQUE);
    agregar_a_paquete(paquete, &num_bloque, sizeof(int));
    agregar_a_paquete(paquete, contenido, swap_block_size);
    enviar_paquete(paquete, socket_swap);
    eliminar_paquete(paquete);

    //espero la confirmacion (SWAP_ESCRITA) y drena el buffer vacio
    recibir_operacion(socket_swap);
    t_list* respuesta = recibir_paquete(socket_swap);
    list_destroy_and_destroy_elements(respuesta, free);

    log_info(memory_logger, "## Escritura del bloque: %d", num_bloque);

    pthread_mutex_unlock(&mutex_swap);
}

void* leer_bloque_swap(int num_bloque){
    pthread_mutex_lock(&mutex_swap);

    t_paquete* paquete = crear_paquete(LEER_BLOQUE);
    agregar_a_paquete(paquete, &num_bloque, sizeof(int));
    enviar_paquete(paquete, socket_swap);
    eliminar_paquete(paquete);

    //espero la respuesta (SWAP_LEIDA) con el contenido del bloque
    recibir_operacion(socket_swap);
    t_list* respuesta = recibir_paquete(socket_swap);

    void* contenido = malloc(swap_block_size);
    memcpy(contenido, list_get(respuesta, 0), swap_block_size);
    list_destroy_and_destroy_elements(respuesta, free);

    log_info(memory_logger, "## Lectura del bloque: %d", num_bloque);

    pthread_mutex_unlock(&mutex_swap);

    return contenido;
}
