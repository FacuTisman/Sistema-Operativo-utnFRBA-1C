#include <utils/hello.h>
#include <utils/conexion.h>

    t_log* logger;
    t_config* config;
    int conexion_scheduler;
    char* ip_scheduler;
    char *puerto_scheduler;
    void ejecutar_sleep(int pid, int);
    void ejecutar_stdin(int pid, int);
    void ejecutar_stdout(int pid, int);  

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
        int bytes= recibir_operacion(conexion_scheduler);
        t_list* paquete_io = recibir_paquete(conexion_scheduler);
        int* p_pid= list_get(paquete_io,0);
        int* param= list_get (paquete_io,1);

        int pid = *p_pid;
        int parametro= *param;

        list_destroy_and_destroy_elements(paquete_io,free);

        if(bytes !=IO_REQUEST){
            log_error(logger,"## Scheduler desconectado");
            break;
        }

        if(strcmp(tipo, "SLEEP") == 0){
        
            ejecutar_sleep(pid, parametro);
        }

        else if(strcmp(tipo, "STDIN") == 0){
            ejecutar_stdin(pid, parametro);
        }
        
        else if(strcmp(tipo, "STDOUT") == 0){
            ejecutar_stdout(pid, parametro);
        }

        log_info(logger, "## PID: %d - FIN de IO", pid);

        op_code confirmacion = FIN_IO;

        send(conexion_scheduler,&confirmacion, sizeof(int),0);
        
    }

    //log_destroy(logger);
    //config_destroy(logger);

    
    return 0;
}

void ejecutar_sleep(int pid, int parametro){
    
    //recibe el tiempo de la socket
    int tiempo_ms = 1000* parametro;

    log_info(logger,"## PID: %d - Haciendo sleep por %d milisegúndos",pid,parametro);

    usleep(tiempo_ms);
}

void ejecutar_stdin(int pid, int cantidad){

    //recibe la cantidad de de caracteres que tiene que leer
    

    log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad);

    char* leido;
    leido= readline("> ");

    char[cantidad]=leido;

    t_paquete* paquete =crear_paquete(SYSCALL_IO_STDIN);
    agregar_a_paquete(paquete,leido,sizeof(strlen(cantidad)));
    enviar_paquete(paquete, conexion_scheduler);
}

void ejecutar_stdout(int pid, int tamanio){
    //Recibir el contenido a imprimir
    //Deberia mandar el tamaño y luego el contenido 

    char* contenido = calloc(tamanio+1, 1);

    if(contenido == NULL){
        printf("a");
        return;
    }

    recv(conexion_scheduler,contenido,tamanio,MSG_WAITALL);

    log_info(logger, "## PID: %d - %s", pid, contenido);

    free(contenido);
    
}
