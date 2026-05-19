#include <utils/hello.h>
#include <utils/conexion.h>

int main(int argc, char* argv[]) {
    
    t_log* logger;
    t_config* config;
    int conexion;

	
	if(argc < 3){
		printf("Uso: %s [archivo config\n] [TIPO]",argv[0]);
		exit(EXIT_FAILURE);
	}
	
    //argv[1] = archivo config
    //argv[2] = tipo "SLEEP" "STDIN" o "STDOUT"

    char* tipo =argv[2];

    //Inciar logger y config

    logger = log_create("io.log","io_LOGGER",1,LOG_LEVEL_INFO);
    config = config_create(argv[1]);

    //Cliente
    char* ip_scheduler = config_get_string_value(config,"IP_SCHEDULER");
    char *puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");
    conexion = crear_conexion(ip_scheduler,puerto_scheduler,IO);
    
    log_info(logger,"Conectado al kernel scheduler");

    enviar_mensaje("hola soy el i/o",conexion);

    while(1) {
        
        int pid;
        int bytes = recibir_operacion(conexion);

        if(strcmp(tipo, "SLEEP") == 0){
           
            ejecutar_sleep(conexion,pid);
        }

        else if(strcmp(tipo, "STDIN") == 0){
            ejecutar_sleep(conexion,pid);
        }
        
        else if(strcmp(tipo, "STDOUT") == 0){
            ejecutar_sleep(conexion,pid);
        }

        log_info(logger, "## PID: %d - FIN de IO", pid);

        op_code confirmacion = FIN_IO;

        send(conexion,&confirmacion, sizeof(int),0);
        
    }

    
    return 0;
}

void ejecutar_sleep(int socket_scheduler, int pid){

    int tiempo_s = recibir_operacion(socket_scheduler);
    usleep(tiempo_ms*1000);
}

void ejecutar_stdin(int socket_scheduler, int pid){

    
}

void ejecutar_stdout(int socket_scheduler, int pid){
    //Recibir el contenido a imprimir 

    
    
}
