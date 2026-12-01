#ifndef CLIENTE_H_INCLUDED
#define CLIENTE_H_INCLUDED
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define ERROR 0
#define EXITO 1
#define MAX_TAM_MSJ 8192
SOCKET iniciarCliente(int puerto, char* direccion);
int enviarMensaje(char* msj, SOCKET skt);
void recibirMensaje(SOCKET skt, char* msjOut);
void limpiarSesion(SOCKET skt);


#endif // CLIENTE_H_INCLUDED
