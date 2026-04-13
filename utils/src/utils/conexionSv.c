#include"conexionSv.h"

void check(int x, t_log *logger, char *mensaje, int socket_servidor, struct addrinfo *servinfo)
{
    if (x == -1) {
        log_error(logger, "%s: %s", mensaje, strerror(errno));
        if (socket_servidor != -1) close(socket_servidor);
        if (servinfo != NULL)      freeaddrinfo(servinfo);
        exit(EXIT_FAILURE);
    }
}

int iniciar_servidor(t_log *logger, char *puerto, char *mensaje)
{
    int socket_servidor = -1;
    int err;
    struct addrinfo hints, *servinfo = NULL;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags    = AI_PASSIVE;

    err = getaddrinfo(NULL, puerto, &hints, &servinfo);
    if (err != 0) {
        log_error(logger, "getaddrinfo: %s", gai_strerror(err));
        exit(EXIT_FAILURE);
    }

    socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    check(socket_servidor, logger, "socket",socket_servidor, servinfo);

    err = setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));
    check(err,logger, "setsockopt",  socket_servidor, servinfo);

    err = bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
    check(err,logger, "bind",socket_servidor, servinfo);

    err = listen(socket_servidor, SOMAXCONN);

    check(err,logger, "listen",socket_servidor, servinfo);

    freeaddrinfo(servinfo);
    log_info(logger, "Server: %s", mensaje);
    return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log *logger, char *mensaje){
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    if (socket_cliente == -1) {
        log_error(logger, "accept: %s", strerror(errno));
        return -1;
    }
    log_info(logger, "%s", mensaje);
    return socket_cliente;
}

int recibir_operacion(int socket_cliente){
	int cod_op;
	if(recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{
		close(socket_cliente);
		return -1;
	}
}

void* recibir_buffer(int* size, int socket_cliente)
{
	void * buffer;

	recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	buffer = malloc(*size);
	recv(socket_cliente, buffer, *size, MSG_WAITALL);

	return buffer;
}

void recibir_mensaje(int socket_cliente,t_log * logger)
{
	int size;
	char* buffer = recibir_buffer(&size, socket_cliente);
	log_info(logger,"Me llego el mensaje %s", buffer);
	free(buffer);
}

t_list* recibir_paquete(int socket_cliente)
{
	int size;
	int desplazamiento = 0;
	void * buffer;
	t_list* valores = list_create();
	int tamanio;

	buffer = recibir_buffer(&size, socket_cliente);
	while(desplazamiento < size)
	{
		memcpy(&tamanio, buffer + desplazamiento, sizeof(int));
		desplazamiento+=sizeof(int);
		char* valor = malloc(tamanio);
		memcpy(valor, buffer+desplazamiento, tamanio);
		desplazamiento+=tamanio;
		list_add(valores, valor);
	}
	free(buffer);
	return valores;
}
