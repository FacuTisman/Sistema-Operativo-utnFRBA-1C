#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {

    t_log* logger;
    t_config* config;
    int conexion;

    //Inciar logger y config

    logger = log_create("swap.log","SWAR_LOGGER",1,LOG_LEVEL_INFO);
    config = config_create("swap.config");

    //Cliente
    char* ip_memory = config_get_string_value(config,"IP_MEMORY");
    char *puerto_kernel_memory= config_get_string_value(config,"PUERTO_MEMORY");
    conexion = crear_conexion(ip_memory,puerto_kernel_memory);
    log_info(logger,"Conectado al kernel memory");
    enviar_mensaje("hola soy el swap",conexion);


    return 0;
}
