#include <utils/hello.h>
#include <utils/conexion.h>



void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}

t_log* iniciar_logger(char * nombre_archivo, char* nombre_proceso)
{
	t_log* nuevo_logger =log_create(nombre_archivo,nombre_proceso, 1,LOG_LEVEL_INFO);
	if (nuevo_logger==NULL)
	{
		perror("No se pudo inicializar el log");
		abort();
	}

	return nuevo_logger;
}




t_config* iniciar_config(void)
{
	t_config* nuevo_config= config_create("cliente.config");
	if(nuevo_config==NULL){
		perror("ERROR AL CARGAR EL CONFIG");
		abort();
	}
	return nuevo_config;
}

void leer_consola(t_log* logger)
{
	char* leido;

	leido = readline("> ");
	log_info(logger, ">> %s",leido);

	while(strcmp(leido,"")!= 0){
		free(leido);
		leido= readline("> ");
		log_info (logger,">> %s",leido);

	}


	free(leido);


}
/*
void paquete(int conexion)
{

	char* leido;
	t_paquete* paquete= crear_paquete(PAQUETE);
	leido = readline("> ");
	agregar_a_paquete(paquete,leido,strlen(leido)+1);

	while(strcmp(leido,"")!= 0){
		free(leido);
		leido= readline("> ");
		agregar_a_paquete(paquete,leido,strlen(leido)+1);

	}
	enviar_paquete(paquete,conexion);

	free(leido);
	eliminar_paquete(paquete);
	
}
*/

void terminar_programa(int conexion, t_log* logger, t_config* config)
{
	liberar_conexion(conexion);
	log_destroy(logger);
	config_destroy(config);
}

void enviar_contexto(t_contextoEjecucion* contexto, int socket_a_enviar){
	t_paquete* contexto_proceso = crear_paquete(CONTEXTO);
	agregar_a_paquete(contexto_proceso,&contexto->PC,sizeof(uint32_t));
	agregar_a_paquete(contexto_proceso,&contexto->pid,sizeof(int));
	agregar_a_paquete(contexto_proceso,&contexto->registros, sizeof(t_registrosCpu));

	int cant = list_size(contexto->tabla_segmentos);
    agregar_a_paquete(contexto_proceso, &cant, sizeof(int));
    
    // Después cada segmento
    for (int i = 0; i < cant; i++) {
        t_segmento* seg = list_get(contexto->tabla_segmentos, i);
        agregar_a_paquete(contexto_proceso, seg, sizeof(t_segmento));
    }
    
    enviar_paquete(contexto_proceso, socket_a_enviar);
    eliminar_paquete(contexto_proceso);
}

t_contextoEjecucion* recibir_contexto(int socket_recibir) {
    t_contextoEjecucion* contexto = malloc(sizeof(t_contextoEjecucion));
    t_list* elementos = recibir_paquete(socket_recibir);

    uint32_t* pc        = list_get(elementos, 0);
    int*      pid       = list_get(elementos, 1);
    t_registrosCpu* reg = list_get(elementos, 2);
    int*      cant      = list_get(elementos, 3);

    contexto->PC        = *pc;
    contexto->pid       = *pid;
    contexto->registros = *reg;
    int n_segmentos     = *cant;  // copiar el valor antes de free

    contexto->tabla_segmentos = list_create();
    for (int i = 0; i < n_segmentos; i++) {
        t_segmento* seg_original = list_get(elementos, 4 + i);
        t_segmento* seg_copia    = malloc(sizeof(t_segmento));
        *seg_copia = *seg_original;
        list_add(contexto->tabla_segmentos, seg_copia);
    }

    list_destroy_and_destroy_elements(elementos, free);  
    return contexto;
}

t_contextoEjecucion* recibir_contexto_sin_opcode(int socket_recibir) {
    int opcode=recibir_operacion(socket_recibir);
	printf("DEBUG opcode consumido: %d, CONTEXTO vale: %d\n", opcode, CONTEXTO);
    fflush(stdout);
	t_contextoEjecucion* contexto_recibido=recibir_contexto(socket_recibir);

	return contexto_recibido;
}