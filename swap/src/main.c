#include <utils/hello.h>

int main(int argc, char* argv[]) {

    t_log* logger;
    t_config* config;
    int conexion;
    char* ip;
    char* puerto;

    //Inciar logger y config

    logger = log_create("swap.log","SWAR_LOG",1,LOG_LEVEL_INFO);
    config = config_create("swap.config");

    //conexion

    



    saludar("swap");
    return 0;
}
