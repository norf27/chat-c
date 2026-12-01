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
            fflush(stdin);
            continue;
        }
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
            fflush(stdin);
            system("pause");
        }
    }while(opcion != 0);
    return 1;
}





