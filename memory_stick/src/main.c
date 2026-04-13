#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {

    t_log* logger;
	t_config* config;

    logger = log_create("memory_stick.log","MEMORY_STICK_LOGGER",1,LOG_LEVEL_INFO);
    config= config_create("memory_stick.config");

    //Cliente
    char* ip_memory = config_get_string_value(config,"IP_MEMORY");
    char *puerto_kernel_memory= config_get_string_value(config,"PUERTO_MEMORY");
    int conexion = crear_conexion(ip_memory,puerto_kernel_memory);

    //Servidor
    char* puerto_escucha= config_get_string_value(config,"PUERTO_ESCUCHA");
    int server_memory_stick = iniciar_servidor(logger,puerto_escucha,"Memory stick conectado");

	log_info(logger, "Servidor listo para recibir al cliente (Cpu)");
	
    int cliente = esperar_cliente(server_memory_stick,logger,"Se conecto el cliente");



    return 0;
}

