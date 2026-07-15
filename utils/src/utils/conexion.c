#include"conexion.h"
#include <errno.h>
#include <sys/time.h>
#include <stdarg.h>

// [FASE0-DBG] Instrumentación temporal para confirmar la causa del freeze. QUITAR al terminar.
void fase0_dbg(const char* fmt, ...) {
	struct timeval tv;
	gettimeofday(&tv, NULL);
	struct tm tm_now;
	localtime_r(&tv.tv_sec, &tm_now);
	char ts[16];
	strftime(ts, sizeof(ts), "%H:%M:%S", &tm_now);
	fprintf(stderr, "[FASE0-DBG %s.%03ld] ", ts, (long)(tv.tv_usec / 1000));
	va_list ap;
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fprintf(stderr, "\n");
	fflush(stderr);
}

//PARTE CLIENTE

void* serializar_paquete(t_paquete* paquete, int bytes)
{
	void * magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return magic;
}

int crear_conexion(char *ip, char* puerto, int handshake)
{
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo

	int err = connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);
    if(err == -1) {
        freeaddrinfo(server_info);
        close(socket_cliente);
        printf("❌ ERROR: No se pudo conectar al servidor en el puerto %s. ¿Está prendido?\n", puerto);
        return -1; 
    }

	freeaddrinfo(server_info);

	send(socket_cliente, &handshake, sizeof(int), 0); //realiza handshake
	return socket_cliente;
}

void enviar_mensaje(int cod_op, char* mensaje, int socket_cliente)
{
	t_paquete* paquete = malloc(sizeof(t_paquete));

	paquete->codigo_operacion = cod_op;
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = strlen(mensaje) + 1;
	paquete->buffer->stream = malloc(paquete->buffer->size);
	memcpy(paquete->buffer->stream, mensaje, paquete->buffer->size);

	int bytes = paquete->buffer->size + 2*sizeof(int);

	void* a_enviar = serializar_paquete(paquete, bytes);

	send(socket_cliente, a_enviar, bytes, 0);

	free(a_enviar);
	eliminar_paquete(paquete);
}


void crear_buffer(t_paquete* paquete)
{
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = 0;
	paquete->buffer->stream = NULL;
}

t_paquete* crear_paquete(int operacion)
{
	t_paquete* paquete = malloc(sizeof(t_paquete));
	paquete->codigo_operacion = operacion;
	crear_buffer(paquete);
	return paquete;
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio)
{
	paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio + sizeof(int));

	memcpy(paquete->buffer->stream + paquete->buffer->size, &tamanio, sizeof(int));
	memcpy(paquete->buffer->stream + paquete->buffer->size + sizeof(int), valor, tamanio);

	paquete->buffer->size += tamanio + sizeof(int);
}

void enviar_paquete(t_paquete* paquete, int socket_cliente)
{
	int bytes = paquete->buffer->size + 2*sizeof(int);
	void* a_enviar = serializar_paquete(paquete, bytes);

	send(socket_cliente, a_enviar, bytes, 0);

	free(a_enviar);
}

void eliminar_paquete(t_paquete* paquete)
{
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
}

void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}

//PARTE SERVIDOR

void check(int x, t_log *logger, char *mensaje, int socket_servidor, struct addrinfo *servinfo)
{
    if (x == -1) {
        log_error(logger, "%s: %s", mensaje, strerror(errno));
        if (socket_servidor != -1) close(socket_servidor);
        if (servinfo != NULL)      freeaddrinfo(servinfo);
        exit(EXIT_FAILURE);
    }
}

void iterator(char* value,t_log* logger) {
	log_info(logger,"%s", value);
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


int esperar_cliente(int socket_servidor, t_log *logger, char *mensaje)
{
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    
	if (socket_cliente == -1) {
        log_error(logger, "accept: %s", strerror(errno));
        return -1;
    }
    log_info(logger, "%s", mensaje);
    return socket_cliente;
}

int recibir_operacion(int socket_cliente)
{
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

	// [FASE0-DBG] capturamos cuánto devolvió el primer recv del tamaño.
	int _r1 = recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	if (_r1 != (int)sizeof(int)) {
		// recv corto/cierre: síntoma directo de desincronización del stream.
		fase0_dbg("recibir_buffer: recv(size) devolvio %d (esperaba 4) sock=%d -> posible desync/cierre", _r1, socket_cliente);
	}
	if (*size <= 0) { // Si el paquete viene vacío o corrupto
        return NULL;  // Lo atajamos antes de que se rompa el TCP
    }

	// [FASE0-DBG] En la Prueba Base ningún paquete legítimo supera ~unos cientos de bytes.
	// Un size > 8192 casi seguro es basura por desincronización: el recv de abajo se va a
	// COLGAR esperando bytes que no llegan. Si esta línea queda como ÚLTIMA del log de un
	// módulo = HANG confirmado (y el size muestra qué valor basura se leyó).
	if (*size > 8192) {
		fase0_dbg("recibir_buffer: SIZE SOSPECHOSO=%d sock=%d -> voy a recv bloqueante (si es la ultima linea = HANG)", *size, socket_cliente);
	}

	buffer = malloc(*size);
	int _r2 = recv(socket_cliente, buffer, *size, MSG_WAITALL);

	if (*size > 8192) {
		fase0_dbg("recibir_buffer: recv(%d) OK devolvio %d sock=%d (no era hang, pero hubo size grande)", *size, _r2, socket_cliente);
	}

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

void enviar_id(int socket,int id_cpu){
	pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
	pthread_mutex_lock(&mutex);
		send(socket, &id_cpu, sizeof(int), 0);
	pthread_mutex_unlock(&mutex);
}

int recibir_id(int socket){
	int id;
	if(recv(socket,&id,sizeof(int),MSG_WAITALL)>0){
        return id;
    }

	else{
        close(socket);
        perror("Hubo un error en mandar el id_CPU");
        return -1;
    }
}

int recibir_int(int socket) {
    int valor;
    int bytes = recv(socket, &valor, sizeof(int), MSG_WAITALL);
    
    if(bytes > 0) {
        return valor;
    } else {
        close(socket);
        perror("Error al recibir int o cliente desconectado");
        return -1;
    }
}

char* recibir_string(int socket) {
    int size;
    char* buffer = recibir_buffer(&size, socket);

    char* string_recibido = malloc(size + 1);
    memcpy(string_recibido, buffer, size);
    string_recibido[size] = '\0';

    free(buffer); 
    return string_recibido;
}
