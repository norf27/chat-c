#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include "cliente.h"
#include "server.h"

void finalizarPrograma();
void *recibirYMostrar(void*arg);
void bucleCliente(SOCKET skt);
void mostrarMensajeEntranteProtegido(const char *msj);
static CRITICAL_SECTION gConsolaCs;
static char gBorrador[MAX_TAM_MSJ] = {0};
static size_t gLenBorrador = 0;
void mostrarUso()
{
    puts("para servidor enviar como primer parametro del programa \"server\" y como segundo el puerto");
    puts("para cliente enviar como primer parametro del programa \"client\", como segundo el puerto y como tercero la ip (solo ipv4)");
}

int parsearPuerto(const char *str, int *puertoOut)
{
    char *endPtr = NULL;
    long valor;

    if (str == NULL || str[0] == '\0' || puertoOut == NULL)
    {
        return 0;
    }

    errno = 0;
    valor = strtol(str, &endPtr, 10);

    if (errno != 0 || endPtr == str || *endPtr != '\0')
    {
        return 0;
    }

    if (valor < 1 || valor > 65535)
    {
        return 0;
    }

    *puertoOut = (int)valor;
    return 1;
}

int esIpV4Valida(const char *ip)
{
    struct in_addr addr;

    if (ip == NULL || ip[0] == '\0')
    {
        return 0;
    }

    /* inet_pton con AF_INET exige formato IPv4 estricto (rechaza IPv6 y hostnames) */
    return inet_pton(AF_INET, ip, &addr) == 1;
}
volatile int modo; //0 srv 1 usr, volatile hace que siempre lean el valor nuevo antes de usarla
int main(int argc, char** argv)
{
    signal(SIGTERM, finalizarPrograma);
    signal(SIGINT, finalizarPrograma);
    //parseo hecho con gemini
    int puerto = 0;

    if (argc < 2)
    {
        mostrarUso();
        return 1;
    }
    if (strncmp(argv[1], "server", 7) == 0)
    {
        if (argc != 3)
        {
            printf("Cantidad de argumentos incorrecta para \"server\".\n");
            mostrarUso();
            return 1;
        }

        if (!parsearPuerto(argv[2], &puerto))
        {
            printf("Puerto invalido: \"%s\" (debe ser un numero entre 1 y 65535).\n", argv[2]);
            return 1;
        }
        modo = 0;
        iniciarServer(puerto);
        return 0;
    }
    if (strncmp(argv[1], "client", 7) == 0)
    {
        if (argc != 4)
        {
            printf("Cantidad de argumentos incorrecta para \"client\".\n");
            mostrarUso();
            return 1;
        }

        if (!parsearPuerto(argv[2], &puerto))
        {
            printf("Puerto invalido: \"%s\" (debe ser un numero entre 1 y 65535).\n", argv[2]);
            return 1;
        }

        if (!esIpV4Valida(argv[3]))
        {
            printf("Direccion IPv4 invalida: \"%s\".\n", argv[3]);
            return 1;
        }
        modo = 1;
        InitializeCriticalSection(&gConsolaCs);
        SOCKET skt = iniciarCliente(puerto, argv[3]);
        if (skt == INVALID_SOCKET || skt == (SOCKET)NULL)
        {
            printf("No se pudo iniciar el cliente.\n");
            limpiarSesion(skt);
            return 1;
        }
        printf("conexion exitosa, entrando a chat en servidor: %s\n", argv[3]);
        bucleCliente(skt);
        limpiarSesion(skt);
        return 0;
    }

    printf("Modo desconocido: \"%s\".\n", argv[1]);
    mostrarUso();
    return 1;
}





void finalizarPrograma()
{
    if(modo == 0) //server
        matarServidor();
    else
        modo = 0;
}
void bucleCliente(SOCKET skt)
{
    pthread_t id;
    char mensaje[MAX_TAM_MSJ];
    //crear thread para recibir mensajes
    if (pthread_create(&id, NULL, recibirYMostrar, &skt) != 0) //recibe: variable para almacenar el id, atributos(null es default), funcion a ejecutar y un puntero a algo que recibe como argumento
    {
        perror("pthread_create");
        return;
    }
    while(modo)
    {
        //tamMax -30 por [123.123.123.123][HH:MM:SS] y espacios
        fgets(mensaje, MAX_TAM_MSJ - 28, stdin);
        enviarMensaje(mensaje, skt);
    }
}

void *recibirYMostrar(void*arg)
{
    char msj[MAX_TAM_MSJ];
    while(modo)
    {
        //por ahora solo printf, corregir race condition mas tarde
        recibirMensaje(*(SOCKET*)arg, msj); //esta espera es bloqueante
        mostrarMensajeEntranteProtegido(msj);
    }
    return NULL;
}
//esta parte de aca abajo la hizo gpt


static void limpiarLineaActual(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;

    if (hOut == INVALID_HANDLE_VALUE || !GetConsoleScreenBufferInfo(hOut, &info))
    {
        printf("\r                                                                                \r");
        fflush(stdout);
        return;
    }

    COORD inicio = {0, info.dwCursorPosition.Y};
    DWORD escritos = 0;
    FillConsoleOutputCharacterA(hOut, ' ', info.dwSize.X, inicio, &escritos);
    FillConsoleOutputAttribute(hOut, info.wAttributes, info.dwSize.X, inicio, &escritos);
    SetConsoleCursorPosition(hOut, inicio);
}

/* Llamar desde el hilo receptor cada vez que llega un mensaje */
void mostrarMensajeEntranteProtegido(const char *msj)
{
    if (msj == NULL)
    {
        return;
    }

    EnterCriticalSection(&gConsolaCs);

    limpiarLineaActual();
    printf("%s\n", msj);

    /* Restaurar lo que el usuario estaba escribiendo */
    if (gLenBorrador > 0)
    {
        printf("%s", gBorrador);
    }
    fflush(stdout);

    LeaveCriticalSection(&gConsolaCs);
}
