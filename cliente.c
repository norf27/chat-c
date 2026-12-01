#include "cliente.h"

/*
struct sockaddr_in{
	short int sin_family; 			//familia de direcciones. AF_INET
	unsigned short int sin_port; 	//numero de puerto
	struct in_addr sin_addr;		//estructura que indica la direccion IP
	unsigned char sin_zero[8];		//padding
}

SOCK_STREAM = TCP
*/
int direccionValida(char * direccion);
int puertoValido(int puerto);
int mensajeValido(char * msj);
static int obtenerDireccionLocal(SOCKET skt, char *ipOut, size_t ipCap, int *portOut);
static int obtenerHoraMinutoSegundo(char *buf, size_t tam);
static void imprimirEnLineaAnterior(const char *sufijo);
//enviar puerto donde trabaja y direccion del servidor
SOCKET iniciarCliente(int puerto, char* direccion)
{
    WSADATA wsa; //estructura que almacena datos sobre la implementacion de winsock
    struct sockaddr_in server; //direccion del server
    SOCKET skt;
    printf("Inicializando Winsock...");
	if(WSAStartup(MAKEWORD(2, 2), &wsa) != 0) //makeword le marca que es la version 2.2 y que guarde la info de arranque en wsa
    {
		printf("Error al inicializar winsock\n");
		return (SOCKET)NULL;
	}
	printf("Winsock inicializado\n");

    printf("Creando socket...");
	if((skt = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET)
    {
		printf("Error creando socket\n");
		return (SOCKET)NULL;
	}
	printf("Socket creado\n");

    //configurar la direccion de entrada de info
    server.sin_family = AF_INET; //tipo ipv4
    if(!puertoValido(puerto))
    {
        printf("Puerto invalido\n");
        return (SOCKET)NULL;
    }
    server.sin_port = htons(puerto); //solo de este puerto

    if (!direccionValida(direccion))
    {
        printf("Direccion invalida\n");
        closesocket(skt);
        WSACleanup();
        return (SOCKET)NULL;
    }
    inet_pton(AF_INET, direccion, &server.sin_addr);

    if(connect(skt, (struct sockaddr *)&server, sizeof(server)) < 0)
    {
		printf("Error de conexion\n");
		return (SOCKET)NULL;
	}
	printf("Conexion exitosa\n");

    return skt;
}
int direccionValida(char * direccion) //TODO
{
    struct in_addr addr;
    if (direccion == NULL || direccion[0] == '\0')
    {
        return 0;
    }
    //inet_pton da 1 si la cadena es una valida
    if (inet_pton(AF_INET, direccion, &addr) != 1)
    {
        return 0;
    }
    return 1;
}
int puertoValido(int puerto)
{
    if (puerto < 1 || puerto > 65535)
    {
        return 0;
    }
    return 1;
}
int mensajeValido(char * msj)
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
int enviarMensaje(char *msj, SOCKET skt)
{
    char miIp[50];
    char horaStr[16];
    char msjFinal[MAX_TAM_MSJ];
    int miPuerto = 0;

    if(!mensajeValido(msj) || skt == INVALID_SOCKET)
    {
        printf("Mensaje invalido, no se puede enviar\n");
        return ERROR;
    }

    if(!obtenerDireccionLocal(skt, miIp, sizeof(miIp), &miPuerto))
    {
        snprintf(miIp, sizeof(miIp), "IP-local-desconocida");
    }

    if(!obtenerHoraMinutoSegundo(horaStr, sizeof(horaStr)))
    {
        snprintf(horaStr, sizeof(horaStr), "??:??:??");
    }

    int escritos = snprintf(msjFinal, sizeof(msjFinal), "[%s][%s] %s", miIp, horaStr, msj);
    if (escritos < 0 || (size_t)escritos >= sizeof(msjFinal))
    {
        printf("Mensaje demasiado largo para formatear\n");
        return ERROR;
    }

    if (send(skt, msjFinal, (int)strlen(msjFinal), 0) == SOCKET_ERROR)
    {
        printf("Error al enviar mensaje\n");
        return ERROR;
    }

    imprimirEnLineaAnterior(" [enviado]");
    return EXITO;
}
void recibirMensaje(SOCKET skt, char* msjOut)
{
    char mensaje[MAX_TAM_MSJ];
    int recv_size;
    //printf("Esperando respuesta entrante...\n");
	if((recv_size = recv(skt, mensaje, MAX_TAM_MSJ - 1, 0)) == SOCKET_ERROR)
    {
        printf("Recepcion fallida\n");
        return;
    }

    mensaje[recv_size] = '\0'; //poner \0 por si corto el mensaje
	//printf("%s", mensaje);
	strncpy(msjOut, mensaje, MAX_TAM_MSJ);
}

void limpiarSesion(SOCKET skt)
{
    closesocket(skt);
	WSACleanup();
}

//dios bendiga stack overflow por estas 2 de aca abajo
static int obtenerDireccionLocal(SOCKET skt, char *ipOut, size_t ipCap, int *puertoOut)
{
    struct sockaddr_in addr;
    int len = sizeof(addr);

    if (skt == INVALID_SOCKET || ipOut == NULL || ipCap < INET_ADDRSTRLEN)
    {
        return 0;
    }

    if (getsockname(skt, (struct sockaddr *)&addr, &len) == SOCKET_ERROR)
    {
        return 0;
    }

    if (addr.sin_family != AF_INET)
    {
        return 0;
    }

    if (inet_ntop(AF_INET, &addr.sin_addr, ipOut, (DWORD)ipCap) == NULL)
    {
        return 0;
    }

    if (puertoOut != NULL)
    {
        *puertoOut = ntohs(addr.sin_port);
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


//esta de aca abajo la hizo 100 gpt
static void imprimirEnLineaAnterior(const char *sufijo)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;

    if (hOut == INVALID_HANDLE_VALUE || !GetConsoleScreenBufferInfo(hOut, &info))
    {
        printf("%s\n", sufijo);
        return;
    }

    COORD pos = info.dwCursorPosition;
    if (pos.Y > 0)
    {
        pos.Y -= 1; /* subir a la linea donde hiciste Enter */
        /* Si tu mensaje ocupo mas de una linea de ancho, ajusta pos.Y segun el largo */
        pos.X = info.dwSize.X - 1;
        /* Buscar el ultimo caracter no vacio en esa fila */
        DWORD leidos = 0;
        char linea[512];
        int maxCols = (info.dwSize.X < 512) ? info.dwSize.X : 512;
        COORD inicioFila = {0, pos.Y};
        if (ReadConsoleOutputCharacterA(hOut, linea, maxCols, inicioFila, &leidos))
        {
            int x = (int)leidos - 1;
            while (x >= 0 && (linea[x] == ' ' || linea[x] == '\0'))
            {
                x--;
            }
            pos.X = (SHORT)(x + 1);
        }
        SetConsoleCursorPosition(hOut, pos);
    }

    printf("%s\n", sufijo);
}













