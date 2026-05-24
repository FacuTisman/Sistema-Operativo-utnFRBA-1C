#include <utils/hello.h>
#include <utils/conexion.h>

    t_log* logger;
    t_config* config;
    int conexion_scheduler;
    char* ip_scheduler;
    char *puerto_scheduler;
    void ejecutar_sleep(int pid);
    void ejecutar_stdin(int pid);
    void ejecutar_stdout(int pid);  

int main(int argc, char* argv[]) {

    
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

    ip_scheduler = config_get_string_value(config,"IP_SCHEDULER");
    puerto_scheduler= config_get_string_value(config,"PUERTO_SCHEDULER");
    conexion_scheduler = crear_conexion(ip_scheduler,puerto_scheduler,IO);
    
    int tam_tipo = strlen(tipo)+1;
    send(conexion_scheduler, &tam_tipo, sizeof(int), 0);
    send(conexion_scheduler, tipo,tam_tipo,0);

    log_info(logger,"Conectado al kernel scheduler");

    while(1) {
        
        int pid;
        int bytes = recv(conexion_scheduler, &pid, sizeof(int), MSG_WAITALL);

        if(bytes <=0){
            log_error(logger,"## Scheduler desconectado");
            break;
        }

        if(strcmp(tipo, "SLEEP") == 0){
        
            ejecutar_sleep(pid);
        }

        else if(strcmp(tipo, "STDIN") == 0){
            ejecutar_stdin(pid);
        }
        
        else if(strcmp(tipo, "STDOUT") == 0){
            ejecutar_stdout(pid);
        }

        log_info(logger, "## PID: %d - FIN de IO", pid);

        op_code confirmacion = FIN_IO;

        send(conexion_scheduler,&confirmacion, sizeof(int),0);
        
    }

    //log_destroy(logger);
    //config_destroy(logger);

    
    return 0;
}

void ejecutar_sleep(int pid){
    
    //recibe el tiempo de la socket
    int tiempo_ms = 1000* recibir_operacion(conexion_scheduler);

    log_info(logger,"## PID: %d - Haciendo sleep por %d milisegúndos",pid,tiempo_ms);

    usleep(tiempo_ms);
}

void ejecutar_stdin(int pid){

    //recibe la cantidad de de caracteres que tiene que leer
    int cantidad = recibir_operacion(conexion_scheduler);

    log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad);

    char* buffer =calloc(cantidad + 1, 1);

    if (buffer == NULL){
        printf("no encontre palabra");
        return;
    }

    fgets(buffer, cantidad + 1, stdin);
    send(conexion_scheduler,buffer,cantidad,0);
    free(buffer);
}

void ejecutar_stdout(int pid){
    //Recibir el contenido a imprimir
    //Deberia mandar el tamaño y luego el contenido 

    int tamanio = recibir_operacion(conexion_scheduler);
    char* contenido = calloc(tamanio+1, 1);

    if(contenido == NULL){
        printf("a");
        return;
    }

    recv(conexion_scheduler,contenido,tamanio,MSG_WAITALL);

    log_info(logger, "## PID: %d - %s", pid, contenido);

    free(contenido);
    
}
