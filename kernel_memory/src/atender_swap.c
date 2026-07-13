#include "atender_swap.h"

int socket_swap = -1;
int swap_tamanio_total;
int swap_block_size;
pthread_mutex_t mutex_swap = PTHREAD_MUTEX_INITIALIZER;

//bitmap de bloques ocupados del SWAP (true = ocupado)
static bool* bloques_ocupados = NULL;
static int cantidad_bloques = 0;

void inicializar_bitmap_swap(){
    cantidad_bloques = swap_tamanio_total / swap_block_size;
    bloques_ocupados = calloc(cantidad_bloques, sizeof(bool));
}

int* asignar_bloques_swap(int cantidad){
    pthread_mutex_lock(&mutex_swap);

    //cuento bloques libres
    int libres = 0;
    for(int i = 0; i < cantidad_bloques; i++){
        if(!bloques_ocupados[i]) libres++;
    }

    if(libres < cantidad){
        pthread_mutex_unlock(&mutex_swap);
        return NULL;
    }

    int* asignados = malloc(cantidad * sizeof(int));
    int encontrados = 0;
    for(int i = 0; i < cantidad_bloques && encontrados < cantidad; i++){
        if(!bloques_ocupados[i]){
            bloques_ocupados[i] = true;
            asignados[encontrados] = i;
            encontrados++;
        }
    }

    pthread_mutex_unlock(&mutex_swap);
    return asignados;
}

void liberar_bloques_swap(int* bloques, int cantidad){
    pthread_mutex_lock(&mutex_swap);
    for(int i = 0; i < cantidad; i++){
        bloques_ocupados[bloques[i]] = false;
    }
    pthread_mutex_unlock(&mutex_swap);
}

void escribir_bloque_swap(int num_bloque, void* contenido){
    pthread_mutex_lock(&mutex_swap);

    t_paquete* paquete = crear_paquete(ESCRIBIR_BLOQUE);
    agregar_a_paquete(paquete, &num_bloque, sizeof(int));
    agregar_a_paquete(paquete, contenido, swap_block_size);
    enviar_paquete(paquete, socket_swap);
    eliminar_paquete(paquete);

    //espero la confirmacion (SWAP_ESCRITA) y drena el buffer vacio
    if(recibir_operacion(socket_swap) == -1){
        log_error(memory_logger, "Modulo SWAP desconectado durante escritura del bloque %d", num_bloque);
        socket_swap = -1;
        pthread_mutex_unlock(&mutex_swap);
        return;
    }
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
    if(recibir_operacion(socket_swap) == -1){
        log_error(memory_logger, "Modulo SWAP desconectado durante lectura del bloque %d", num_bloque);
        socket_swap = -1;
        pthread_mutex_unlock(&mutex_swap);
        return NULL;
    }
    t_list* respuesta = recibir_paquete(socket_swap);

    void* contenido = malloc(swap_block_size);
    memcpy(contenido, list_get(respuesta, 0), swap_block_size);
    list_destroy_and_destroy_elements(respuesta, free);

    log_info(memory_logger, "## Lectura del bloque: %d", num_bloque);

    pthread_mutex_unlock(&mutex_swap);

    return contenido;
}
