#include "cliente.h"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define RESET   "\033[0m"
/*
struct sockaddr_in{
	short int sin_family; 			//familia de direcciones. AF_INET
	unsigned short int sin_port; 	//numero de puerto
	struct in_addr sin_addr;		//estructura que indica la direccion IP
	unsigned char sin_zero[8];		//padding
}

SOCK_STREAM = TCP
*/
static SOCKET iniciarCliente(int puerto, char* direccion);
static int direccionValida(char * direccion);
static int puertoValido(int puerto);
static int mensajeValido(char * msj);
static int enviarMensaje(char *msj, SOCKET skt, char* nombre);
static int recibirMensaje(SOCKET skt, char* msjOut);
static void limpiarSesion(SOCKET skt);
static void *recibirYMostrar(void*arg);
int usarCliente(int puerto, char* ipServer, char* nombre);
//enviar puerto donde trabaja y direccion del servidor
static SOCKET iniciarCliente(int puerto, char* direccion)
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
static int direccionValida(char * direccion)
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
static int puertoValido(int puerto)
{
    if (puerto < 1 || puerto > 65535)
    {
        return 0;
    }
    return 1;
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
static int enviarMensaje(char *msj, SOCKET skt, char* nombre)
{
    char msjFinal[MAX_TAM_MSJ];

    if(!mensajeValido(msj) || skt == INVALID_SOCKET)
    {
        printf("Mensaje invalido, no se puede enviar\n");
        return ERROR;
    }
    //agregar nombre al mensaje
    int escritos = snprintf(msjFinal, sizeof(msjFinal), "[%s] %s", nombre, msj);
    if (escritos < 0 || (size_t)escritos >= sizeof(msjFinal))
    {
        printf("Mensaje demasiado largo para formatear\n");
        return ERROR;
    }

    if (send(skt, msjFinal, escritos, 0) == SOCKET_ERROR)
    {
        printf("Error al enviar mensaje\n");
        return ERROR;
    }
    return EXITO;
}
static int recibirMensaje(SOCKET skt, char* msjOut)
{
    char mensaje[MAX_TAM_MSJ];
    int recv_size;
    //printf("Esperando respuesta entrante...\n");
	if((recv_size = recv(skt, mensaje, MAX_TAM_MSJ - 1, 0)) == SOCKET_ERROR)
    {
        printf(RED "Recepcion fallida\n");
        return 0;
    }

    mensaje[recv_size] = '\0'; //poner \0 por si corto el mensaje
	//printf("%s", mensaje);
	strncpy(msjOut, mensaje, MAX_TAM_MSJ);
	return 1;
}

static void limpiarSesion(SOCKET skt)
{
    if (skt != INVALID_SOCKET && skt != (SOCKET)NULL)
    {
        shutdown(skt, SD_BOTH); //shutdown desactiva el enviar o recibir, por ende mata el recv del hilo de recibir y lo desbloquea con error
        closesocket(skt);
    }
	WSACleanup();
}


static void *recibirYMostrar(void*arg)
{
    char msj[MAX_TAM_MSJ];
    while(1)
    {
        //por ahora solo printf, corregir race condition mas tarde
        if(!recibirMensaje(*(SOCKET*)arg, msj))
        {
            printf(RED "finalizo la conexion con el servidor\n" RESET);
            break;
        }
        printf("%s\n", msj);
    }
    return NULL;
}


int usarCliente(int puerto, char* ipServer, char* nombre)
{
    pthread_t id;
    char mensaje[MAX_TAM_MSJ];
    SOCKET skt = iniciarCliente(puerto, ipServer);
    if (skt == INVALID_SOCKET || skt == (SOCKET)NULL)
    {
        printf("No se pudo iniciar el cliente.\n");
        limpiarSesion(skt);
        return ERROR;
    }
    printf(GREEN "conexion exitosa, entrando a chat en servidor: %s usando nombre: %s\n" RESET "use /quit para salir\n", ipServer, nombre);

    //crear thread para recibir mensajes
    if (pthread_create(&id, NULL, recibirYMostrar, &skt) != 0) //recibe: variable para almacenar el id, atributos(null es default), funcion a ejecutar y un puntero a algo que recibe como argumento
    {
        perror("pthread_create");
        return ERROR;
    }

    //entrar en este thread a hacer el loop para que el usuario escriba
    do
    {
        //por ahora es solo un fgets, hay que ver mas adelante cuando arregle la race condition
        //-70 por el nombre y otras cosas
        fgets(mensaje, MAX_TAM_MSJ - 70, stdin);
        mensaje[strcspn(mensaje, "\r\n")] = '\0';
        if(strcmp(mensaje, "/quit") == 0)
        {
            enviarMensaje("se ha desconectado de la sala", skt, nombre);
            break;
        }
        else
        {
            enviarMensaje(mensaje, skt, nombre);
        }
    }while(1);
    limpiarSesion(skt);
    pthread_join(id, NULL);
    return EXITO;
}






