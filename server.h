#ifndef SERVER_H_INCLUDED
#define SERVER_H_INCLUDED
//#define _WIN32_WINNT 0x0600
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <pthread.h>
#include "vectorDinamico.h"
#define ERROR 0
#define EXITO 1
#define MAX_TAM_MSJ 8192

void iniciarServer(int puerto);
#endif // SERVER_H_INCLUDED
