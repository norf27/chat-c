#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include "cliente.h"
#include "server.h"
#include "consola.h"
static void descartar_resto_linea(void);
int main(int argc, char** argv)
{
    int opcion = 0;
    do
    {
        system("cls");
        mostrarMenu();
        if(scanf("%d", &opcion) != 1)
        {
            printf("\n[!] Entrada invalida. Por favor ingrese un numero.\n");
            descartar_resto_linea();
            continue;
        }
        descartar_resto_linea();
        switch (opcion)
        {
        case 1:
        {
            ConexionCliente cl = pedirDatosCliente();
            system("cls");
            usarCliente(cl.puerto, cl.ip, cl.nombre);
            opcion = 0;
            break;
        }
        case 2:
        {
            int puerto = pedirDatosServer();
            system("cls");
            iniciarServer(puerto);
            opcion = 0;
            break;
        }

        case 0:
        {
            printf("\nSaliendo de Sahur Servers...\n");
            break;
        }

        default:
            printf("\n[!] Opcion no valida. Intente de nuevo.\n");
            descartar_resto_linea();
            system("pause");
        }
    }while(opcion != 0);
    return 1;
}

static void descartar_resto_linea(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
    }
}



