#include <utils/hello.h>
#include <utils/conexion.h>

void enviar_confirmacion(int conexion, op_code codigo);

int main(int argc, char* argv[]) {

    if(argc < 2) {
        fprintf(stderr, "Uso: %s [ArchivoConfig]\n", argv[0]);
        return EXIT_FAILURE;
    }

    t_log* logger_swap;
    t_config* config;
    int conexion_km;
    static FILE* archivo_swap = NULL;
    //Inciar logger y config

    logger_swap = log_create("swap.log","SWAP_LOGGER",1,LOG_LEVEL_INFO);
    config = config_create(argv[1]);

    //Cliente
    char* ip_memory = config_get_string_value(config,"IP_MEMORY");
    char* puerto_kernel_memory= config_get_string_value(config,"PUERTO_MEMORY");
    
    int tamanio_archivo= config_get_int_value(config, "SWAP_FILE_SIZE");
    int tamanio_bloque= config_get_int_value(config, "BLOCK_SIZE");
    char* swap_ruta= config_get_string_value(config, "SWAP_FILE_PATH");
    
    archivo_swap= fopen(swap_ruta,"w+");
    if(archivo_swap==NULL){
        perror("Fallo la apertura del archivo swap.config");
        return EXIT_FAILURE;
    }

    conexion_km = crear_conexion_con_reintentos(ip_memory,puerto_kernel_memory,SWAP,
        logger_swap, "Kernel Memory", 30, 1000);
    if(conexion_km == -1) {
        return EXIT_FAILURE;
    }
    log_info(logger_swap,"## Conectado a Kernel Memory");
    
    t_paquete* paquete_info= crear_paquete(PAQUETE);
    agregar_a_paquete(paquete_info,&tamanio_archivo,sizeof(int));
    agregar_a_paquete(paquete_info, &tamanio_bloque, sizeof(int));
    enviar_paquete(paquete_info, conexion_km);
    eliminar_paquete(paquete_info);

    log_info(logger_swap, "SWAP Iniciado - Tamanio %d - Bloque: %d", tamanio_archivo,tamanio_bloque);

    while(1){
        int op_code=recibir_operacion(conexion_km);
        t_list* datos = recibir_paquete(conexion_km);
        int* p_bloque = list_get(datos,0);//ambos datos los tengo que verificar cuando enviemos desde el KM
        int numero_bloque = *p_bloque;
        
        switch (op_code)
        {
        case ESCRIBIR_BLOQUE:
            void* contenido= list_get(datos,1);
            fseek(archivo_swap, numero_bloque*tamanio_bloque,SEEK_SET);
            fwrite(contenido, 1, tamanio_bloque, archivo_swap);
            fflush(archivo_swap);
            log_info(logger_swap,"## Escritura del bloque: %d", numero_bloque);
            enviar_confirmacion(conexion_km, SWAP_ESCRITA);
            list_destroy_and_destroy_elements(datos, free);
            break;

        case LEER_BLOQUE:
            list_destroy_and_destroy_elements(datos,free);

            void* buffer = malloc(tamanio_bloque);
            fseek(archivo_swap, numero_bloque*tamanio_bloque,SEEK_SET);
            fread(buffer,1,tamanio_bloque,archivo_swap);
            log_info(logger_swap,"## Lectura del bloque: %d", numero_bloque);
            t_paquete* respuesta = crear_paquete(SWAP_LEIDA);
            agregar_a_paquete(respuesta, buffer,tamanio_bloque);
            enviar_paquete(respuesta,conexion_km);
            eliminar_paquete(respuesta);
            free(buffer);
            break;
        
        default:
            log_warning(logger_swap,"Operacion desconocida");
            list_destroy_and_destroy_elements(datos, free);
            break;
        }
    }
    return 0;
}

void enviar_confirmacion(int conexion, op_code codigo)
{
    t_paquete* paquete=crear_paquete(codigo);
    enviar_paquete(paquete,conexion);
    eliminar_paquete(paquete);
}
