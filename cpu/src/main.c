#include <utils/hello.h>
#include <utils/conexionCli.h>
int main(int argc, char* argv[]) {
    t_log* logger = iniciar_logger("cpu.log","LOGGER_CPU");
    t_config* config= config_create("cpu.config");

//conexion 1 
   char* ip=config_get_string_value(config,"IP");
    char* puerto_kernel_scheduler= config_get_string_value(config,"PUERTO_K_S");    
    int conexion_kernel_scheduler=crear_conexion(ip,puerto_kernel_scheduler);

//conexion 2

    char* puerto_kernel_memory= config_get_string_value(config,"PUERTO_K_M");   
    int conexion_kernel_memory=crear_conexion(ip,puerto_kernel_memory);


    
    return 0;
}

