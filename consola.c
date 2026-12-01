#include "consola.h"


static void eliminar_salto_linea(char *str, int descarta_exceso);
static int es_cadena_vacia(const char *str);
static int solicitar_nombre(char *destino, size_t tam_destino);
static int solicitar_ipv4(char *destino, size_t tam_destino);
static int solicitar_puerto(int *puerto_salida);
static void descartar_resto_linea(void);
void mostrarMenu()
{
    printf("\n====================================\n");
    printf("           SAHUR SERVERS            \n");
    printf("====================================\n");
    printf("1) Iniciar como cliente\n");
    printf("2) Iniciar como servidor\n");
    printf("0) Salir\n");
    printf("------------------------------------\n");
    printf("Seleccione una opcion: ");
}

ConexionCliente pedirDatosCliente()
{
    ConexionCliente cfg;
    printf("\n[+] Configuracion de Sahur Servers - Modo CLIENTE\n");
    printf("---------------------------------------------------\n");
    descartar_resto_linea();
    solicitar_nombre(cfg.nombre, sizeof(cfg.nombre));
    descartar_resto_linea();
    solicitar_ipv4(cfg.ip, sizeof(cfg.ip));
    descartar_resto_linea();
    solicitar_puerto(&cfg.puerto);
    return cfg;
}

static void eliminar_salto_linea(char *str, int descarta_exceso)
{
    char *salto = strchr(str, '\n');
    if (salto != NULL)
    {
        *salto = '\0';
    }
    else if(descarta_exceso)
    {
        // Si no hubo '\n', la entrada superó el tamaño del buffer
        descartar_resto_linea();
    }
}
static int es_cadena_vacia(const char *str)
{
    for (size_t i = 0; str[i] != '\0'; i++)
    {
        if (!isspace((unsigned char)str[i]))
        {
            return 0;
        }
    }
    return 1;
}
static int solicitar_nombre(char *destino, size_t tam_destino)
{
    char temp[256];

    while (1)
    {
        descartar_resto_linea();
        printf("Ingrese su nombre (max. %d caracteres): ", MAX_NOMBRE);
        if (fgets(temp, sizeof(temp), stdin) == NULL)
        {
            return -1;
        }

        // Si no hay '\n', el usuario escribió más de lo que cabe en temp
        eliminar_salto_linea(temp, 1);

        size_t len = strlen(temp);
        if (len == 0 || es_cadena_vacia(temp))
        {
            printf("[!] El nombre no puede estar vacio.\n");
            continue;
        }

        if (len > MAX_NOMBRE)
        {
            printf("[!] El nombre excede el maximo de %d caracteres (ingreso %lu). Intente de nuevo.\n", MAX_NOMBRE, (unsigned long)len);
            continue;
        }

        snprintf(destino, tam_destino, "%s", temp);
        return 0;
    }
}

static int solicitar_ipv4(char *destino, size_t tam_destino)
{
    char entrada[MAX_IP_STR];
    struct in_addr addr;

    while (1)
    {
        printf("Ingrese la direccion IPv4 del servidor: ");
        if (fgets(entrada, sizeof(entrada), stdin) == NULL)
        {
            return -1;
        }
        eliminar_salto_linea(entrada, 1);

        // inet_pton valida estrictamente el formato IPv4 decimal con puntos
        if (inet_pton(AF_INET, entrada, &addr) == 1)
        {
            snprintf(destino, tam_destino, "%s", entrada);
            return 0;
        }

        printf("[!] Direccion IPv4 invalida. Ejemplo valido: 192.168.1.10\n");
    }
}

static int solicitar_puerto(int *puerto_salida)
{
    char entrada[MAX_PUERTO_STR];
    char *fin = NULL;
    long valor;

    while (1)
    {
        descartar_resto_linea();
        printf("Ingrese el puerto (1 - 65535): ");
        if (fgets(entrada, sizeof(entrada), stdin) == NULL)
        {
            return -1;
        }
        eliminar_salto_linea(entrada, 1);

        if (es_cadena_vacia(entrada))
        {
            printf("[!] El puerto no puede estar vacio.\n");
            continue;
        }

        errno = 0;
        valor = strtol(entrada, &fin, 10);

        // Omitir espacios finales si los hubiera
        while (fin != NULL && *fin != '\0' && isspace((unsigned char)*fin))
        {
            fin++;
        }

        if (errno == ERANGE || fin == entrada || (fin != NULL && *fin != '\0'))
        {
            printf("[!] Puerto invalido. Ingrese solo un numero entero.\n");
            continue;
        }

        if (valor < 1 || valor > 65535)
        {
            printf("[!] Puerto fuera de rango. Debe estar entre 1 y 65535.\n");
            continue;
        }

        *puerto_salida = (int)valor;
        return 0;
    }
}

int pedirDatosServer()
{
    int puerto;
    printf("\n[+] Configuracion de Sahur Servers - Modo SERVIDOR\n");
    printf("----------------------------------------------------\n");
    descartar_resto_linea();
    solicitar_puerto(&puerto);
    return puerto;
}

static void descartar_resto_linea(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
    }
}









































































