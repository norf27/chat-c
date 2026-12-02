#include "server.h"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define RESET   "\033[0m"
#define MENSAJE_INVALIDO 2
typedef struct
{
    char nombre[33];
    char ip[16];
}Cliente; //para el algun momento mostrar los clientes o poder seguirlos un poco mejor
int serverCorriendo;
static int mensajeValido(char * msj);
static int puertoValido(int puerto);
static int obtenerHoraMinutoSegundo(char *buf, size_t tam);
static int resolverMensaje(SOCKET mensajero, ArrayDinamico* listaSockets);
static void enviarAlResto(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets);
static void limpiar(ArrayDinamico * listaSockets);
static void sacarNombre(const char * src, char * out);
static int procesarComando(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets);

volatile int finalizarEjecucion = 0; //si es 1 es que llamaron cortar todo

void iniciarServer(int puerto)
{
    WSADATA wsa;
	SOCKET servidor; //es donde voy a escuchar
    struct sockaddr_in server, cliente;
	printf("Inicializando Winsock...");
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        printf("Error al inicializar Winsock\n");
        return;
    }
	printf("Winsock inicializado\n");
    printf("Creando socket...");
	if((servidor = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET)
	{
		printf("Error creando socket\n");
		WSACleanup();
        return;
	}
	printf("Socket creado\n");

	server.sin_family = AF_INET;
	if(!puertoValido(puerto))
    {
        printf("Puerto invalido\n");
        closesocket(servidor);
        WSACleanup();
        return;
    }
	server.sin_port = htons(puerto);
	server.sin_addr.s_addr = INADDR_ANY; //cualquier cliente puede conectarse

	//el bind es decir este socket escucha este puerto y trabaja con estas direcciones (en este caso todas) y el protocolo
	if(bind(servidor, (struct sockaddr*)&server, sizeof(server)) == SOCKET_ERROR)
    {
		printf("Error al realizar el bind\n");
        closesocket(servidor);
        WSACleanup();
        return;
	}
	printf("Bind realizado\n");

	if(listen(servidor, 5) == SOCKET_ERROR)
    {
        printf("Error en listen\n");
        closesocket(servidor);
        WSACleanup();
        return;
    }
    printf("servidor escuchando en el puerto %d\n", puerto);

    ArrayDinamico listaSockets;
    if(!crearVector(&listaSockets, sizeof(WSAPOLLFD), 30))
    {
        closesocket(servidor);
        WSACleanup();
        return;
    }
    WSAPOLLFD pollStruct;
    pollStruct.fd = servidor;  //socket en el q escucha el server
    pollStruct.events = POLLRDNORM;//si hay datos para leer
    pollStruct.revents = 0; //inicializo en 0, osea sin salida
    agregarVector(&listaSockets, &pollStruct);
    //agregar en pos 0 el del servidor
    while(1)
    {
        //lo actualizo por si realloc cambia la cosa de memoria
        WSAPOLLFD *pfds = (WSAPOLLFD *)listaSockets.info;
        int eventos = WSAPoll(pfds, getSize(&listaSockets), -1); //espera bloqueante infinita
        if (eventos == SOCKET_ERROR) //si da -1 es pq hubo un error, que lo muestre
        {
            printf("WSAPoll error: %d\n", WSAGetLastError());
            break;
        }
        if (eventos <= 0)
            continue;
        pfds = (WSAPOLLFD *)listaSockets.info; //chanchada pero es mas facil acceder asi solo para leer
        if(pfds[0].revents & POLLRDNORM) //si hubo algun evento y este es justo del 0 (socket del servidor) y es de tipo pidiendo conexion
        {
            puts("nuevo cliente");
            int tam = sizeof(cliente);
            SOCKET nuevoCliente = accept(servidor, (struct sockaddr*)&cliente, &tam);
            if(nuevoCliente != INVALID_SOCKET)
            {
                WSAPOLLFD nuevo;
                nuevo.fd = nuevoCliente;
                nuevo.events = POLLRDNORM;
                nuevo.revents = 0;
                agregarVector(&listaSockets, &nuevo);
            }
            eventos--;
            pfds = (WSAPOLLFD *)listaSockets.info; //por si realloc movio el bloque
        }
        size_t total = getSize(&listaSockets);
        size_t i = 1;
        while(i < total && eventos > 0) //mientras haya eventos y queden sin revisar
        {
            if (pfds[i].revents != 0)
            {
                eventos--;
                if(pfds[i].revents & (POLLERR | POLLHUP)) //si hay algun error en el socket sacarlo
                {
                    puts("error en socket, cerrando");
                    closesocket(pfds[i].fd);
                    WSAPOLLFD sacado;
                    sacarPosVector(&listaSockets, i, &sacado);
                    pfds = (WSAPOLLFD *)listaSockets.info;
                    total = getSize(&listaSockets);
                    continue; //no incrementar i pq el ultimo elemento paso a la posicion i
                }

                if(pfds[i].revents & POLLRDNORM) //si hay un mensaje
                {
                    puts("mensaje recibido");
                    int seguirConectado = resolverMensaje(pfds[i].fd, &listaSockets); //funcion que resuelve si hay que enviar o que hay que hacer
                    if(!seguirConectado) //desconexion o error
                    {
                        closesocket(pfds[i].fd);
                        WSAPOLLFD sacado;
                        sacarPosVector(&listaSockets, i, &sacado);
                        pfds = (WSAPOLLFD *)listaSockets.info;
                        total = getSize(&listaSockets);
                        continue; //el ultimo elemento ahora esta en i
                    }
                }
            }
            i++;
        }
    }

    limpiar(&listaSockets);
}

static int mensajeValido(char * msj)
{
    size_t len = 0;

    if (msj == NULL)
    {
        return 0;
    }
    //busqueda por si no hay \0, strlen sigue hasta indefinido
    while (len < MAX_TAM_MSJ && msj[len] != '\0')
    {
        len++;
    }
    //si estaba vacio o si no tenia \0 hasta MAX_TAM_MSJ
    if (len == 0 || len == MAX_TAM_MSJ)
    {
        return 0;
    }
    return 1;
}
static int enviarMensaje(const char* msj, SOCKET skt)
{
    char msjFinal[MAX_TAM_MSJ];
    char hora[30];
    if(!mensajeValido(msj))
    {
        printf("Mensaje invalido, no se puede enviar\n");
        return MENSAJE_INVALIDO;
    }
    obtenerHoraMinutoSegundo(hora, 30);
    snprintf(msjFinal, MAX_TAM_MSJ, "[%s]%s", hora, msj);
	if(send(skt, msjFinal, strlen(msjFinal), 0) < 0)
    {
		printf("Error al enviar mensaje\n");
		return ERROR;
	}
	printf("Mensaje enviado exitosamente\n");
    return EXITO;
}
static int puertoValido(int puerto)
{
    if (puerto < 1 || puerto > 65535)
    {
        return 0;
    }
    return 1;
}
static int obtenerHoraMinutoSegundo(char *buf, size_t tam)
{
    time_t ahora; //genera hora de ahora pero con todo junto hora, min, seg, etc
    struct tm *infoLocal; //struct con todo x separado

    if (buf == NULL || tam < 9)
    {
        return 0;
    }

    ahora = time(NULL); //tiempo como segundos desde nosecuando
    if (ahora == (time_t)-1) //si ahora fallo
    {
        return 0;
    }

    infoLocal = localtime(&ahora);
    if (infoLocal == NULL)
    {
        return 0;
    }

    return strftime(buf, tam, "%H:%M:%S", infoLocal) > 0;
}

static int resolverMensaje(SOCKET mensajero, ArrayDinamico* listaSockets)
{
    char buf[MAX_TAM_MSJ];
    int n = recv(mensajero, buf, MAX_TAM_MSJ - 1, 0);
    if(n<=0)
        return 0;
    buf[n] = '\0';
    if(!procesarComando(mensajero, buf, listaSockets)) //si no es comando es un mensaje comun
        enviarAlResto(mensajero, buf, listaSockets);
    return 1;

}
static void enviarAlResto(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets)
{
    WSAPOLLFD sacado;
    for(int i = 1; i<getSize(listaSockets);i++) //arranca desde 1 pq el 0 es el servidor propio
    {
        leerPosVector(listaSockets, i, &sacado);
        if(sacado.fd == mensajero) //que no se lo mande a si mismo
            continue;
        if(enviarMensaje(msj, sacado.fd) == MENSAJE_INVALIDO)
        {
            enviarMensaje(RED "[servidor]El mensaje que quisiste enviar tenia un error"RESET, mensajero);
            break; //si es invalido no se lo voy a poder mandara nadie
        }
    }
}

static void limpiar(ArrayDinamico * listaSockets)
{
    WSAPOLLFD sacado;
    //cerrar todos los sockets
    for(int i = 0; i<getSize(listaSockets);i++) //aca si que desde el 0 pq tambien quiero matar mi socket
    {
        leerPosVector(listaSockets, i, &sacado);
        closesocket(sacado.fd);
    }
    //borrar vector
    destruirVector(listaSockets);
    WSACleanup();
}
static void sacarNombre(const char * src, char * out)
{
    char * inicio = strchr(src, ']') + 2;//1 para salir del ] y otro por el espacio dps
    strcpy(out, inicio);
}
static int procesarComando(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets)
{
    char sinNombre[MAX_TAM_MSJ];
    sacarNombre(msj, sinNombre);
    puts(sinNombre);
    if(strncmp(sinNombre, "/count", 7) == 0) //devolver al que mando el mensaje la cantidad de personas en la sala
    {
        char rta[MAX_TAM_MSJ];
        snprintf(rta, MAX_TAM_MSJ, "[Servidor] En la sala hay %d participantes actualmente", getSize(listaSockets)-1); //-1 x el server
        enviarMensaje(rta, mensajero);
        return 1; //era un comando
    }
    return 0;
}
