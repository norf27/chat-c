#include "server.h"

int serverCorriendo;
static int agregarCliente(SOCKET* clientes, SOCKET cliente);
static void sacarCliente(SOCKET* clientes, SOCKET cliente);
static int mensajeValido(char * msj);
static int enviarMensaje(char* msj, SOCKET skt);
static void enviarAlResto(SOCKET* clientes, char * mensaje, SOCKET emisor);
static void inicializarClientes(SOCKET* clientes, int n);
static int ponerNoBloqueante(SOCKET skt);
static void limpiarServer(SOCKET* servidor, SOCKET* clientes);
static int puertoValido(int puerto);
void matarServidor();
static int obtenerHoraMinutoSegundo(char *buf, size_t tam);
void iniciarServer(int puerto)
{
    WSADATA wsa;
	SOCKET servidor; //es donde voy a escuchar
	SOCKET clientes[MAX_CLIENTES];
    struct sockaddr_in server, cliente;
    inicializarClientes(clientes, MAX_CLIENTES);
    int longitud_cliente = sizeof(struct sockaddr_in);
    char buffer[MAX_TAM_MSJ];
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

	if(listen(servidor, MAX_CLIENTES) == SOCKET_ERROR)
    {
        printf("Error en listen\n");
        closesocket(servidor);
        WSACleanup();
        return;
    }
    printf("servidor escuchando en el puerto %d\n", puerto);
    ponerNoBloqueante(servidor);
    serverCorriendo = 1;
    while(serverCorriendo)
    {
        longitud_cliente = sizeof(struct sockaddr_in);
        SOCKET nuevoCliente = accept(servidor, (struct sockaddr*)&cliente, &longitud_cliente);
        if(nuevoCliente != INVALID_SOCKET)
        {
            if(!ponerNoBloqueante(nuevoCliente)) //cambiar de bloqueante a no bloqueante para polling (sida pero bueno)
            {
                printf("Error al poner como no bloqueante el cliente %s, no se agrego a la lista\n", inet_ntoa(cliente.sin_addr));
                char rechazo[] = "Tu conexion fue rechazada, prueba mas tarde\n";
                enviarMensaje(rechazo, nuevoCliente);
                closesocket(nuevoCliente);
            }
            else if(!agregarCliente(clientes, nuevoCliente)) //probar de agregar, si da error es pq esta lleno
            {
                printf("Error al agregar a la lista al cliente %s\n", inet_ntoa(cliente.sin_addr));
                char rechazo2[] = "La sala se encuentra llena, prueba mas tarde\n";
                enviarMensaje(rechazo2, nuevoCliente);
                closesocket(nuevoCliente);
            }
            else
            {
                printf("se conecto con exito el cliente %s\n", inet_ntoa(cliente.sin_addr));
            }
        }
        //si no hay nadie nuevo buscar
        for(int i = 0; i<MAX_CLIENTES; i++)
        {
            if(clientes[i] == INVALID_SOCKET)
                continue; //que haga el i++ de una y pruebe el proximo

            int recibido = recv(clientes[i], buffer, MAX_TAM_MSJ - 1, 0); //reccv no bloqueante, si hay algo devuelve el tam de lo recibido
            if(recibido > 0)
            {
                buffer[recibido] = '\0'; //por si esta cortado por tam poner fin
                enviarAlResto(clientes, buffer, clientes[i]);
            }
            else if(recibido == 0)//si da 0 es pq cerro la conexion el cliente
            {
                printf("se desconecto un cliente\n");
                sacarCliente(clientes, clientes[i]);
            }
            else
            {
                int err = WSAGetLastError(); //da el ultimo error
                if(err != WSAEWOULDBLOCK) //si el "error" es que no es bloqueante que lo ignore, si paso otra cosa que saque al cliente
                {
                    printf("Error en recv (%d), desconectando cliente\n", err);
                    sacarCliente(clientes, clientes[i]);
                }
            }
        }
        Sleep(5);

    }
    limpiarServer(&servidor, clientes);
}

static int agregarCliente(SOCKET* clientes, SOCKET cliente)
{
    for (int i = 0; i < MAX_CLIENTES; i++) //recorre todos los slots, si no hay ninguno libre da 0
    {
        if (clientes[i] == INVALID_SOCKET)
        {
            clientes[i] = cliente;
            return 1;
        }
    }
    return 0;
}
static void sacarCliente(SOCKET* clientes, SOCKET cliente)
{
    for (int i = 0; i < MAX_CLIENTES; i++) //recorre todos los slots, si no hay ninguno libre da 0
    {
        if (clientes[i] == cliente)
        {
            closesocket(clientes[i]);
            clientes[i] = INVALID_SOCKET;
            return;
        }
    }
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
static int enviarMensaje(char* msj, SOCKET skt)
{
    char msjFinal[MAX_TAM_MSJ];
    char hora[30];
    if(!mensajeValido(msj))
    {
        printf("Mensaje invalido, no se puede enviar\n");
        return ERROR;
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

static void enviarAlResto(SOCKET* clientes, char * mensaje, SOCKET emisor)
{
    for(int i = 0; i<MAX_CLIENTES;i++)
    {
        if(clientes[i] != emisor && clientes[i] != INVALID_SOCKET)
            enviarMensaje(mensaje, clientes[i]);
    }
}

static void inicializarClientes(SOCKET* clientes, int n)
{
    for (int i = 0; i < n; i++)
    {
        clientes[i] = INVALID_SOCKET;
    }
}

static int ponerNoBloqueante(SOCKET skt)
{
    u_long modo = 1; //1 no bloqueante, 0 bloqueante
    //https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-ioctlsocket
    //por si me olvido de donde saque esto
    return !ioctlsocket(skt, FIONBIO, &modo); //retorna 0 si esta todo bien y 1 si da error
}

static void limpiarServer(SOCKET* servidor, SOCKET* clientes)
{
    char aviso[] = "El servidor esta cerrando, seras desconectado\n";
    if (clientes != NULL)
    {
        for(int i = 0; i < MAX_CLIENTES; i++)
        {
            if(clientes[i] != INVALID_SOCKET)
            {
                enviarMensaje(aviso, clientes[i]);
                closesocket(clientes[i]);
                clientes[i] = INVALID_SOCKET;
            }
        }
    }

    if (servidor != NULL && *servidor != INVALID_SOCKET)
    {
        closesocket(*servidor);
        *servidor = INVALID_SOCKET;
    }
    WSACleanup();
}
static int puertoValido(int puerto)
{
    if (puerto < 1 || puerto > 65535)
    {
        return 0;
    }
    return 1;
}
void matarServidor()
{
    serverCorriendo = 0;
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


