#ifndef CONSOLA_H_INCLUDED
#define CONSOLA_H_INCLUDED
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600 //necesario para inet_pton en Windows (Vista+)
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#define MAX_NOMBRE 32
#define BUFFER_NOMBRE (MAX_NOMBRE + 1) //32  + \0
#define MAX_IP_STR 64
#define MAX_PUERTO_STR 16
typedef struct
{
    int puerto;
    char ip[MAX_IP_STR];
    char nombre[BUFFER_NOMBRE];
}ConexionCliente;
void mostrarMenu();
ConexionCliente pedirDatosCliente();
int pedirDatosServer();
#endif // CONSOLA_H_INCLUDED
