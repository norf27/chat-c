#ifndef SERVER_H_INCLUDED
#define SERVER_H_INCLUDED
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define ERROR 0
#define EXITO 1
#define MAX_TAM_MSJ 8192
#define MAX_CLIENTES 5
void iniciarServer(int puerto);
void matarServidor();
#endif // SERVER_H_INCLUDED
