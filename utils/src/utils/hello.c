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

