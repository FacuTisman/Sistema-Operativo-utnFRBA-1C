#include <utils/hello.h>
#include <utils/conexion.h>

    t_log* logger;
    t_config* config;
    int conexion_scheduler;
    char* ip_scheduler;
    char *puerto_scheduler;
    void ejecutar_sleep(int pid, uint32_t);
    void ejecutar_stdin(int pid, uint32_t);
    void ejecutar_stdout(int pid, void* a_imprimir, uint32_t cantidad);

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
    
    // Reintento acotado: el Scheduler puede vivir en otra VM y tardar en levantar.
    int max_intentos = config_has_property(config, "INTENTOS_CONEXION")
        ? config_get_int_value(config, "INTENTOS_CONEXION") : 30;
    int retardo_ms = config_has_property(config, "RETARDO_CONEXION_MS")
        ? config_get_int_value(config, "RETARDO_CONEXION_MS") : 1000;

    int intentos = 0;
    conexion_scheduler = crear_conexion(ip_scheduler, puerto_scheduler, IO);
    while (conexion_scheduler == -1 && intentos < max_intentos) {
        intentos++;
        log_warning(logger,
            "Scheduler no disponible. Reintentando en %d ms (intento %d/%d)...",
            retardo_ms, intentos, max_intentos);
        usleep(retardo_ms * 1000);
        conexion_scheduler = crear_conexion(ip_scheduler, puerto_scheduler, IO);
    }

    if(conexion_scheduler == -1) {
        log_error(logger,
            "Abortando: el Scheduler no está disponible tras %d intentos.", max_intentos);
        return EXIT_FAILURE; // Cortamos el programa acá
    }

    int tam_tipo = strlen(tipo)+1;
    send(conexion_scheduler, &tam_tipo, sizeof(int), 0);
    send(conexion_scheduler, tipo,tam_tipo,0);

    log_info(logger,"Conectado al kernel scheduler");

    while(1) {
        int bytes= recibir_operacion(conexion_scheduler);
        

        if(bytes !=IO_REQUEST){
            log_error(logger,"## Scheduler desconectado");
            break;
        }

        if(strcmp(tipo, "SLEEP") == 0){
            t_list* paquete_io = recibir_paquete(conexion_scheduler);
            int* p_pid= list_get(paquete_io,0);
            uint32_t* param = list_get(paquete_io,1);

            

            int pid = *p_pid;
            uint32_t parametro= *param;

            list_destroy_and_destroy_elements(paquete_io,free);
            ejecutar_sleep(pid, parametro);
        }

        else if(strcmp(tipo, "STDIN") == 0){
            t_list* paquete_io = recibir_paquete(conexion_scheduler);
            int* p_pid= list_get(paquete_io,0);
            uint32_t* param = list_get(paquete_io,1);

        

            int pid = *p_pid;
            uint32_t parametro= *param;

            list_destroy_and_destroy_elements(paquete_io,free);
            ejecutar_stdin(pid, parametro);
        }
        
        else if(strcmp(tipo, "STDOUT") == 0){
            t_list* paquete_io = recibir_paquete(conexion_scheduler);
            int* p_pid= list_get(paquete_io,0);
            void* param = list_get(paquete_io,1);
            uint32_t* p_tam = list_get(paquete_io, 2);

            int pid = *p_pid;
            uint32_t tamanio = *p_tam;

            ejecutar_stdout(pid, param, tamanio);

            list_destroy_and_destroy_elements(paquete_io,free);
        }
    }

    //log_destroy(logger);
    //config_destroy(logger);

    
    return 0;
}

void ejecutar_sleep(int pid, uint32_t parametro){
    uint32_t tiempo_ms = 1000 * parametro;
    log_info(logger,"## PID: %d - Haciendo sleep por %d milisegundos", pid, parametro);
    usleep(tiempo_ms);
    
    log_info(logger, "## PID: %d - Fin de IO", pid);
    op_code fin_io = FIN_IO;
    send(conexion_scheduler,&fin_io,sizeof(int),0);
}

void ejecutar_stdin(int pid, uint32_t cantidad){
    log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad);
    char* leido = readline("> ");

    char* buffer_seguro = calloc(1, cantidad);
    strncpy(buffer_seguro, leido, cantidad);

    log_info(logger, "## PID: %d - Fin de IO", pid);

    t_paquete* paquete = crear_paquete(FIN_IO);
    agregar_a_paquete(paquete, buffer_seguro, cantidad); 
    enviar_paquete(paquete, conexion_scheduler);
    eliminar_paquete(paquete);
    
    free(buffer_seguro); 
    free(leido); 
}

void ejecutar_stdout(int pid, void* a_imprimir, uint32_t cantidad){
    char* contenido = (char*) a_imprimir;

    log_info(logger, "## PID: %d - %.*s", pid, cantidad, contenido);
    

    log_info(logger, "## PID: %d - Fin de IO", pid);
    op_code fin_io = FIN_IO;
    send(conexion_scheduler,&fin_io,sizeof(int),0);
}