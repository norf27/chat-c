#ifndef CLIENTE_H_INCLUDED
#define CLIENTE_H_INCLUDED
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600 //necesario para inet_pton en Windows (Vista+)
#endif
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdbool.h>
#define ERROR 0
#define EXITO 1
#define MAX_TAM_MSJ 8192
int usarCliente(int puerto, char* ipServer, char* nombre);


#endif // CLIENTE_H_INCLUDED
