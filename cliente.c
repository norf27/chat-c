#include "cliente.h"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define RESET   "\033[0m"
#include "cifrado.h"
/*
struct sockaddr_in{
	short int sin_family; 			//familia de direcciones. AF_INET
	unsigned short int sin_port; 	//numero de puerto
	struct in_addr sin_addr;		//estructura que indica la direccion IP
	unsigned char sin_zero[8];		//padding
}

SOCK_STREAM = TCP
*/
//struct para controlar el imprimir si el usuario esta escribiendo
typedef struct {
    pthread_mutex_t mtx; //mutex para no pisarse (aunque sea 1 segundo puede pasar sino)
    const char *prompt; //Cosa al principio de la consola
    const char *borrador_actual; //lo que se esta escribiendo antes de apretar enter
    volatile bool debe_redibujar; //para saber si tiene que dibujar de vuelta
} EstadoConsola;

typedef struct { //struct para poder pasarle al thread 2 argumentos a traves de uno
    SOCKET skt;
    EstadoConsola *ec;
    unsigned char clave[32];
} ArgsReceptor;
static SOCKET iniciarCliente(int puerto, char* direccion);
static int direccionValida(char * direccion);
static int puertoValido(int puerto);
static int mensajeValido(char * msj);
static int enviarMensaje(char *msj, SOCKET skt, unsigned char * claveAes);
static int recibirMensaje(SOCKET skt, char* msjOut, const unsigned char * clave);
static void limpiarSesion(SOCKET skt);
static void *recibirYMostrar(void*arg);
static void imprimirSobreLinea(EstadoConsola *ec, char *texto);
static int leerLineaEditable(char *buf, size_t tam, const char *prompt, volatile bool *debe_redibujar);
int conectado = 1;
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
static int enviarMensaje(char *msj, SOCKET skt, unsigned char * claveAes)
{
    unsigned char cifrado[MAX_TAM_MSJ + 28];
    if(!mensajeValido(msj) || skt == INVALID_SOCKET)
    {
        printf("Mensaje invalido, no se puede enviar\n");
        return ERROR;
    }
    int tamCifrado = aes_cifrar(claveAes, (unsigned char *)msj, (int)strlen(msj), cifrado);
    if (tamCifrado <= 0)
    {
        printf("Error al cifrar mensaje\n");
        return ERROR;
    }
    if (enviar_frame(skt, cifrado, (uint32_t)tamCifrado) != 0)
    {
        printf("Error al enviar mensaje\n");
        return ERROR;
    }
    return EXITO;
}
static int recibirMensaje(SOCKET skt, char* msjOut, const unsigned char * clave)
{
    unsigned char mensaje[MAX_TAM_MSJ + 28];
    uint32_t lenFrame = 0;
    if (recibir_frame(skt, mensaje, sizeof(mensaje), &lenFrame) != 0 || lenFrame == 0)
    {
        printf(RED "Recepcion fallida\n" RESET);
        conectado = 0;
        return 0;
    }

    unsigned char textoPlano[MAX_TAM_MSJ];
    int tamPlano = aes_descifrar(clave, mensaje, (int)lenFrame, textoPlano);
    if (tamPlano < 0 || tamPlano >= MAX_TAM_MSJ)
    {
        return 0;
    }

    memcpy(msjOut, textoPlano, (size_t)tamPlano);
    msjOut[tamPlano] = '\0';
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
    ArgsReceptor *args = (ArgsReceptor *)arg; //para recibir 2 argumentos a traves de uno
    char msj[MAX_TAM_MSJ];
    while(1)
    {
        if(!recibirMensaje(args->skt, msj, args->clave))
        {
            imprimirSobreLinea(args->ec, RED "finalizo la conexion con el servidor" RESET);
            break;
        }
        imprimirSobreLinea(args->ec, msj);
    }
    return NULL;
}

int usarCliente(int puerto, char* ipServer)
{
    pthread_t id;
    char mensaje[MAX_TAM_MSJ];
    unsigned char clave[32];
    SOCKET skt = iniciarCliente(puerto, ipServer);
    //a partir de aca empiezan vars para el control de la cosola
    char borrador[MAX_TAM_MSJ - 70] = {0}; //lo que se estaba escribiendo se va almacenar aca
    EstadoConsola ec;
    pthread_mutex_init(&ec.mtx, NULL); //crear mutex
    ec.prompt = "> "; //poner el prompt elegido
    ec.borrador_actual = borrador; //el borrador asignado a la struct
    ec.debe_redibujar = true; //si debe poner de vuelta la linea que estaba escribiendo el usuario
    ArgsReceptor args; //para mandar al thread recibidor 2 cosas como una sola, el socket y el estado de consola para escribir
    args.skt = skt;
    args.ec = &ec;
    //fin variables para consola
    if (skt == INVALID_SOCKET || skt == (SOCKET)NULL)
    {
        printf("No se pudo iniciar el cliente.\n");
        limpiarSesion(skt);
        return ERROR;
    }
    //inicia parte DH
    EVP_PKEY *keyCliente = generarLlaveDH();// crear llave propia
    if(!keyCliente)
    {
        puts(RED "Error al generar llave DH del cliente" RESET);
        return 0;
    }

    unsigned char pubClienteRaw[DH_RAW_LEN];
    if (!dh_pub_a_raw256(keyCliente, pubClienteRaw)) //pasar llave a binario
    {
        puts(RED "Error al exportar llave publica DH a raw" RESET);
        EVP_PKEY_free(keyCliente);
        return 0;
    }
    //enviar llave en forma binaria
    if(enviar_frame(skt, pubClienteRaw, DH_RAW_LEN) != 0)
    {
        puts(RED "Error al enviar llave publica DH" RESET);
        EVP_PKEY_free(keyCliente);
        return 0;
    }

    unsigned char pubServidorRaw[DH_RAW_LEN];
    uint32_t tamRta = 0;
    if(recibir_frame(skt, pubServidorRaw, sizeof(pubServidorRaw), &tamRta) != 0 || tamRta != DH_RAW_LEN) //recibir llave raw
    {
        puts(RED "Error al recibir llave publica DH del servidor" RESET);
        EVP_PKEY_free(keyCliente);
        return 0;
    }

    EVP_PKEY *keyServidor = dh_raw256_a_pub_key(pubServidorRaw); //convertir raw a llave recibida
    if(!keyServidor)
    {
        puts(RED "Error al iniciar conexion cifrada" RESET);
        EVP_PKEY_free(keyCliente);
        return 0;
    }

    size_t tamSec = 0;
    char *sec = derivarSecreto(keyCliente, keyServidor, &tamSec);
    //ya use las llaves asi que las limpio
    EVP_PKEY_free(keyServidor);
    EVP_PKEY_free(keyCliente);
    if(!sec)
    {
        puts(RED "Error al derivar secreto compartido" RESET);
        return 0;
    }

    //generar clave y dps limpiar secreto
    generarClave(sec, tamSec, clave);
    OPENSSL_free(sec);

    //enviar el ok cifrado
    enviarMensaje("ok", skt, clave);
    printf(GREEN "conexion exitosa, entrando a sala de espera del servidor: %s\n" RESET "use /quit para salir\n", ipServer);
    memcpy(args.clave, clave, 32);
    //crear thread para recibir mensajes
    if (pthread_create(&id, NULL, recibirYMostrar, &args) != 0) //recibe: variable para almacenar el id, atributos(null es default), funcion a ejecutar y un puntero a algo que recibe como argumento
    {
        //perror("pthread_create");
        pthread_mutex_destroy(&ec.mtx); //borrar el mutex si falla el hilo
        limpiarSesion(skt);
        return ERROR;
    }

    //entrar en este thread a hacer el loop para que el usuario escriba
    do
    {


        int estado = leerLineaEditable(borrador, sizeof(borrador), ec.prompt, &ec.debe_redibujar);
        //1 = el usuario apreto enter
        //0 = se corto para imprimir otra cosa
        if (estado == 1)
        {
            //si el usuario quiere imprimir poner en mensaje lo que el usuario quiere mandar
            snprintf(mensaje, sizeof(mensaje), "%s", borrador);
            if(strcmp(borrador, "/quit") == 0)
            {
                enviarMensaje(mensaje, skt, clave);
                borrador[0] = '\0';
                break;
            }
            enviarMensaje(mensaje, skt, clave);
            borrador[0] = '\0'; //limpiar borrador
        }
        Sleep(15); //sleep para que no se vuelva loco
    }while(conectado);
    system("pause");
    limpiarSesion(skt);
    pthread_join(id, NULL); //esperar a que termine el hilo que recibe (va a tirar error el recv rapido pq le hicimos un shutdown)
    pthread_mutex_destroy(&ec.mtx); //matar el mutex
    return EXITO;
}
//basicamente si llamas a imprimirSobreLinea es un imprimir pero protegiendo lo que escribe el usuario
//necesita algun lugar donde guardar lo que estaba escribiendo y un mutex
//aca abajo funciones de gpt, no me voy a poner a entender como funciona la consola
/*
 * Lee una linea tecla a tecla sin bloquear eternamente en Enter.
 * - buf: arreglo donde se guarda lo escrito hasta el momento (y al final la linea completa).
 * - tam: tamano maximo de buf (incluyendo '\0').
 * - prompt: texto que se muestra al inicio de la linea (ej. "> ").
 * - debe_redibujar: puntero a flag (ej. seteado a true por otro hilo cuando imprime un mensaje).
 *
 * Retorna:
 *   1 -> el usuario presiono Enter (linea lista en buf)
 *   0 -> no se completo aun (se puede volver a llamar conservando buf)
 *  -1 -> error de consola
 */
static int leerLineaEditable(char *buf, size_t tam, const char *prompt, volatile bool *debe_redibujar)
{
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == INVALID_HANDLE_VALUE || buf == NULL || tam < 2)
    {
        return -1;
    }

    static size_t len = 0;
    static size_t ultima_impresion_len = 0;
    static bool inicializado = false;

    if (!inicializado)
    {
        len = strlen(buf);
        if (len >= tam)
        {
            len = tam - 1;
            buf[len] = '\0';
        }
        ultima_impresion_len = 0;
        inicializado = true;
    }

    if (debe_redibujar != NULL && *debe_redibujar)
    {
        *debe_redibujar = false;
        ultima_impresion_len = 0; // fuerza redibujar el prompt + lo que ya escribio
    }

    if (ultima_impresion_len == 0)
    {
        printf("\r%s%s", prompt ? prompt : "", buf);
        fflush(stdout);
        ultima_impresion_len = len;
    }

    DWORD eventos_disponibles = 0;
    if (!GetNumberOfConsoleInputEvents(hIn, &eventos_disponibles) || eventos_disponibles == 0)
    {
        return 0;
    }

    INPUT_RECORD rec;
    DWORD leidos = 0;

    while (GetNumberOfConsoleInputEvents(hIn, &eventos_disponibles) && eventos_disponibles > 0)
    {
        if (!ReadConsoleInput(hIn, &rec, 1, &leidos) || leidos == 0)
        {
            return -1;
        }

        if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown)
        {
            WORD vk = rec.Event.KeyEvent.wVirtualKeyCode;
            char ch = rec.Event.KeyEvent.uChar.AsciiChar;

            if (vk == VK_RETURN)
            {
                buf[len] = '\0';
                printf("\n");
                fflush(stdout);
                len = 0;
                ultima_impresion_len = 0;
                inicializado = false;
                return 1;
            }
            else if (vk == VK_BACK)
            {
                if (len > 0)
                {
                    len--;
                    buf[len] = '\0';
                }
            }
            else if ((unsigned char)ch >= 32 && (unsigned char)ch != 127)
            {
                if (len + 1 < tam)
                {
                    buf[len++] = ch;
                    buf[len] = '\0';
                }
            }

            // Redibuja la linea actual y limpia caracteres sobrantes si se borro
            size_t prompt_len = prompt ? strlen(prompt) : 0;
            size_t total_anterior = prompt_len + ultima_impresion_len;
            size_t total_actual = prompt_len + len;

            printf("\r%s%s", prompt ? prompt : "", buf);
            if (total_anterior > total_actual)
            {
                size_t diff = total_anterior - total_actual;
                for (size_t i = 0; i < diff; i++)
                {
                    putchar(' ');
                }
                // Vuelve al final del texto actual
                printf("\r%s%s", prompt ? prompt : "", buf);
            }
            fflush(stdout);
            ultima_impresion_len = len;
        }
    }

    return 0;
}

/*
 * Llama a esta funcion desde cualquier otra funcion o hilo
 * para imprimir un mensaje sin romper la linea que el usuario esta escribiendo.
 */
static void imprimirSobreLinea(EstadoConsola *ec, char *texto)
{
    if (ec == NULL || texto == NULL)
    {
        return;
    }

    pthread_mutex_lock(&ec->mtx);

    // 1. Limpia la linea completa donde esta el borrador actual
    putchar('\r');
    printf("\x1b[2K");

    // 2. Normaliza secuencias \n literales y luego imprime
    size_t j = 0;
    for (size_t i = 0; texto[i] != '\0'; i++)
    {
        if (texto[i] == '\\' && texto[i + 1] == 'n')
        {
            texto[j++] = '\n';
            i++;
        }
        else
        {
            texto[j++] = texto[i];
        }
    }
    texto[j] = '\0';

    printf("%s", texto);
    size_t tlen = strlen(texto);
    if (tlen == 0 || texto[tlen - 1] != '\n')
    {
        putchar('\n');
    }

    // 3. Avisa al lector de teclado que debe volver a dibujar prompt + borrador
    ec->debe_redibujar = true;

    fflush(stdout);
    pthread_mutex_unlock(&ec->mtx);
}


