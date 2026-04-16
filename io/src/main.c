#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {
    
    t_log* logger;
    t_config* config;
    int conexion;

    //Inciar logger y config

    logger = log_create("io.log","io_LOGGER",1,LOG_LEVEL_INFO);
    config = config_create("io.config");

    //Cliente
    char* ip_scheduler = config_get_string_value(config,"IP_SCHEDULER");
    char *puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");
    conexion = crear_conexion(ip_scheduler,puerto_scheduler);
    
    log_info(logger,"Conectado al kernel scheduler");

    enviar_mensaje("hola soy el i/o",conexion);

    return 0;
}
