#include "server.h"
#include "cifrado.h"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define RESET   "\033[0m"
#define MENSAJE_INVALIDO 2
#define MAX_NOMBRE 32
#define MATAR_CONEXION 0
#define ESPERANDO_CONFIRMACION 1
#define ESPERANDO_NOMBRE 2
#define CONFIRMADO 3
typedef struct
{
    char nombre[33];
    char ip[16];
    int estadoActual; //0 recien conectado a sala de espera, 1 clave generada, 2 ok recibido, 3 confirmado con nombre
    unsigned char claveAes[32];
}Cliente; //para el algun momento mostrar los clientes o poder seguirlos un poco mejor

typedef struct
{
    SOCKET sktServer; //para saber donde escuchar por clientes
    SOCKET sktInterrumpir; //para saber desde donde disparar la interrupcion para el otro hilo
    ArrayDinamico* listaSockets; //si esta en esto 2 arrays es pq paso la sala de espera
    ArrayDinamico* clientes;
}DatosSalaEspera;
static int mensajeValido(const char * msj);
static int puertoValido(int puerto);
static int obtenerHoraMinutoSegundo(char *buf, size_t tam);
static int resolverMensaje(SOCKET mensajero, ArrayDinamico* listaSockets, ArrayDinamico* clientes);
static void enviarAlResto(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets, ArrayDinamico * clientes);
static void limpiar(ArrayDinamico * listaSockets);
static int procesarComando(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets, ArrayDinamico* clientes);
static void *salaEspera(void * arg);
static void limpiarTodo(ArrayDinamico * clientes, ArrayDinamico * listaSockets, ArrayDinamico * espera, ArrayDinamico * clientesEspera);
int obtenerIpV4String(const struct sockaddr *addr, char *ipBuf, size_t tamBuf);
int comparar(void * wsa, void * socket);
static void enviarAviso(const char * msj, ArrayDinamico * listaSockets, ArrayDinamico * clientes);
static int enviarMensaje(const char* msj, SOCKET skt, ArrayDinamico * sockets, ArrayDinamico * clientes, int posEnviada);
static int procesarSolicitudUnirse(SOCKET emisor, ArrayDinamico * sockets, ArrayDinamico * clientes);
int enviar_clave_publica_dh(SOCKET skt, EVP_PKEY **out_key_priv_pub);
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; //lock porque va a haber 2 threads, 1 de sala de espera y 1  de reenvio de mensajes, los 2 usan el vector dinamico con la lista de sockets, asi no se chocan

void iniciarServer(int puerto)
{
    WSADATA wsa;
	SOCKET servidor; //es donde voy a escuchar
    struct sockaddr_in server;
	printf("Inicializando Winsock...");
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        printf("Error al inicializar Winsock\n");
        return;
    }
	printf("Winsock inicializado\n");
    printf("Creando socket...");
	if((servidor = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET)
	{
		printf("Error creando socket\n");
		WSACleanup();
        return;
	}
	printf("Socket creado\n");

	server.sin_family = AF_INET;
	if(!puertoValido(puerto))
    {
        printf("Puerto invalido\n");
        closesocket(servidor);
        WSACleanup();
        return;
    }
	server.sin_port = htons(puerto);
	server.sin_addr.s_addr = INADDR_ANY; //cualquier cliente puede conectarse

	//el bind es decir este socket escucha este puerto y trabaja con estas direcciones (en este caso todas) y el protocolo
	if(bind(servidor, (struct sockaddr*)&server, sizeof(server)) == SOCKET_ERROR)
    {
		printf("Error al realizar el bind\n");
        closesocket(servidor);
        WSACleanup();
        return;
	}
	printf("Bind realizado\n");

	if(listen(servidor, 5) == SOCKET_ERROR)
    {
        printf("Error en listen\n");
        closesocket(servidor);
        WSACleanup();
        return;
    }
    printf("servidor escuchando en el puerto %d\n", puerto);

    ArrayDinamico listaSockets;
    if(!crearVector(&listaSockets, sizeof(WSAPOLLFD), 30))
    {
        closesocket(servidor);
        WSACleanup();
        return;
    }
    ArrayDinamico clientes;
    if(!crearVector(&clientes, sizeof(Cliente), 30))
    {
        closesocket(servidor);
        WSACleanup();
        return;
    }
    Cliente padding;
    strcpy(padding.nombre, "padding");
    strcpy(padding.ip, "padding");
    agregarVector(&clientes, &padding); //agregar un relleno pq la pos 0 de listaSockets no es un cliente
    //crear un socket del server por si otro hilo quiere sacar del poll al hilo del reenvio de mensajes, ej: agregar alguien nuevo desde thread de aceptacion
    SOCKET interrumpirPoll;
    if((interrumpirPoll = socket(AF_INET, SOCK_STREAM, 0)) == INVALID_SOCKET)
    {
        closesocket(servidor);
        WSACleanup();
		printf("Error creando socket auxiliar\n");
		return;
	}
    struct sockaddr_in aux;
    aux.sin_family = AF_INET;
    aux.sin_port = htons(puerto);
    inet_pton(AF_INET, "127.0.0.1", &aux.sin_addr); //q solo escuche local, nada mas

    //conectar nuevo socket al servidor
    if(connect(interrumpirPoll, (struct sockaddr *)&aux, sizeof(aux)) < 0) //conectar a el otro socket de escucha publico
    {
        closesocket(servidor);
        WSACleanup();
		printf("Error de conexion del socket auxiliar\n");
		return;
	}
	//aceptar en el servidor
	struct sockaddr_in cliente;
	int tam = sizeof(cliente);
	SOCKET interrumpir = accept(servidor, (struct sockaddr*)&cliente, &tam);

	WSAPOLLFD pollStruct;
    pollStruct.fd = interrumpir;  //socket en el q escucha el server
    pollStruct.events = POLLRDNORM;//si hay datos para leer
    pollStruct.revents = 0; //inicializo en 0, osea sin salida
    agregarVector(&listaSockets, &pollStruct);
    //agregar en 0

    pthread_t pSalaEspera;
    DatosSalaEspera de;
    de.sktServer = servidor; //en este escucho para aceptar gente nueva
    de.clientes = &clientes;
    de.sktInterrumpir = interrumpirPoll; //a este le pego para cortar el poll de rtas
    de.listaSockets = &listaSockets;
    //iniciar thread de sala de espera
    pthread_create(&pSalaEspera, NULL, salaEspera, (void*)&de);
    //iniciar loop de trabajo de reenvio
    while(1)
    {

        //lo actualizo por si realloc cambia la cosa de memoria
        WSAPOLLFD *pfds = (WSAPOLLFD *)listaSockets.info;
        int eventos = WSAPoll(pfds, getSize(&listaSockets), -1); //espera bloqueante infinita
        pthread_mutex_lock(&lock); //bloqueo para que no se pueda meter la sala de espera aca mientras la uso
        if (eventos == SOCKET_ERROR) //si da -1 es pq hubo un error, que lo muestre
        {
            printf("WSAPoll error: %d\n", WSAGetLastError());
            break;
        }
        if (eventos <= 0)
        {
            pthread_mutex_unlock(&lock);
            continue;
        }
        pfds = (WSAPOLLFD *)listaSockets.info; //chanchada pero es mas facil acceder asi solo para leer

        //si hubo algun evento y este es justo del 0 (socket auxiliar) solo queria cortar la espera para que pase algo
        if(pfds[0].revents & POLLRDNORM)
        {
            char basura[30];
            recv(pfds[0].fd, basura, 30, 0);
            eventos--;
        }
        size_t total = getSize(&listaSockets);
        size_t i = 1; //desde el 1 pq el 0 no es cliente
        while(i < total && eventos > 0) //mientras haya eventos y queden sin revisar
        {
            if (pfds[i].revents != 0)
            {
                eventos--;
                if(pfds[i].revents & (POLLERR | POLLHUP)) //si hay algun error en el socket sacarlo
                {
                    puts("error en socket, cerrando");
                    closesocket(pfds[i].fd);
                    WSAPOLLFD sacado;
                    Cliente c;
                    sacarPosVector(&listaSockets, i, &sacado);
                    sacarPosVector(&clientes, i, &c);
                    char aviso[MAX_TAM_MSJ];
                    sprintf(aviso, "%s abandono el chat", c.nombre);
                    enviarAviso(aviso, &listaSockets, &clientes); //enviar aviso de que se fue
                    pfds = (WSAPOLLFD *)listaSockets.info;
                    total = getSize(&listaSockets);
                    continue; //no incrementar i pq el ultimo elemento paso a la posicion i
                }

                if(pfds[i].revents & POLLRDNORM) //si hay un mensaje
                {
                    puts("mensaje recibido");
                    int seguirConectado = resolverMensaje(pfds[i].fd, &listaSockets, &clientes); //funcion que resuelve si hay que enviar o que hay que hacer
                    if(!seguirConectado) //desconexion o error
                    {
                        closesocket(pfds[i].fd);
                        WSAPOLLFD sacado;
                        Cliente c;
                        sacarPosVector(&listaSockets, i, &sacado);
                        sacarPosVector(&clientes, i, &c);
                        pfds = (WSAPOLLFD *)listaSockets.info;
                        total = getSize(&listaSockets);
                        continue; //el ultimo elemento ahora esta en i
                    }
                }
            }
            i++;
        }
        pthread_mutex_unlock(&lock); //dejo 1 cacho para q se pueda meter el de aceptar y dps sigo
    }

    limpiar(&listaSockets);
}

static int mensajeValido(const char * msj)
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
static int enviarMensaje(const char* msj, SOCKET skt, ArrayDinamico * sockets, ArrayDinamico * clientes, int posEnviada)
{
    char msjFinal[MAX_TAM_MSJ];
    char hora[30];
    if(!mensajeValido(msj))
    {
        printf("Mensaje invalido, no se puede enviar\n");
        return MENSAJE_INVALIDO;
    }
    //formatear mensaje
    obtenerHoraMinutoSegundo(hora, 30);
    int n = snprintf(msjFinal, MAX_TAM_MSJ, "[%s]%s\n", hora, msj);
    if (n < 0 || n >= MAX_TAM_MSJ)
    {
        printf("Mensaje truncado o error de formato\n");
        return ERROR;
    }
    //buscar cliente
    int pos = posEnviada < 0 ? getPos(sockets, &skt, comparar) : posEnviada; //si posEnviada es <0 significa no se la pos del cliente, buscala vos, sino ya la se (EJ: envio a todos secuencial desde enviar a todos, asi evito 2 vueltas)
    if(pos == -1)
        return ERROR;
    Cliente c;
    leerPosVector(clientes, pos, &c);
    //cifrar
    unsigned char msjCifrado[MAX_TAM_MSJ + 28];
    int tamCifrado = aes_cifrar(c.claveAes, (unsigned char*)msjFinal, strlen(msjFinal), msjCifrado);
	if(enviar_frame(skt, msjCifrado, (uint32_t)tamCifrado) != 0)
    {
        printf("Error al enviar mensaje\n");
        return ERROR;
    }
	printf("Mensaje enviado exitosamente\n");
    return EXITO;
}
static int puertoValido(int puerto)
{
    if (puerto < 1 || puerto > 65535)
    {
        return 0;
    }
    return 1;
}
static int obtenerHoraMinutoSegundo(char *buf, size_t tam)
{
    time_t ahora; //genera hora de ahora pero con todo junto hora, min, seg, etc
    struct tm *infoLocal; //struct con todo x separado

    if (buf == NULL || tam < 9)
    {
        return 0;
    }

    ahora = time(NULL); //tiempo como segundos desde nosecuando
    if (ahora == (time_t)-1) //si ahora fallo
    {
        return 0;
    }

    infoLocal = localtime(&ahora);
    if (infoLocal == NULL)
    {
        return 0;
    }

    return strftime(buf, tam, "%H:%M:%S", infoLocal) > 0;
}

static int resolverMensaje(SOCKET mensajero, ArrayDinamico* listaSockets, ArrayDinamico* clientes)
{
    unsigned char buf[MAX_TAM_MSJ + 28];
    uint32_t lenFrame = 0;
    if (recibir_frame(mensajero, buf, sizeof(buf), &lenFrame) != 0 || lenFrame == 0) //error o cierre en frame
        return 0;

    int pos = getPos(listaSockets, &mensajero, comparar);
    if(pos == -1) //error falopa, revisar, deberia siempre estar
        return 0;

    Cliente c;
    leerPosVector(clientes, pos, &c);

    unsigned char texto[MAX_TAM_MSJ];
    int tamPlano = aes_descifrar(c.claveAes, buf, (int)lenFrame, texto);
    if(tamPlano <= 0 || tamPlano >= MAX_TAM_MSJ)
        return 0;

    texto[tamPlano] = '\0';
    if(!procesarComando(mensajero, (char*)texto, listaSockets, clientes)) // si no es comando es un mensaje comun
        enviarAlResto(mensajero, (char*)texto, listaSockets, clientes);

    return 1;
}
static void enviarAlResto(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets, ArrayDinamico * clientes)
{
    WSAPOLLFD sacado;
    char msjFinal[MAX_TAM_MSJ];
    //buscar nombre de forma super ineficiente
    int i = getPos(listaSockets, &mensajero, comparar);
    Cliente cli;
    leerPosVector(clientes, i, &cli);
    snprintf(msjFinal, MAX_TAM_MSJ -1, "[%s] %s", cli.nombre, msj);
    puts(msj);
    for(i = 1; i<getSize(listaSockets);i++) //arranca desde 1 pq el 0 es el servidor propio
    {
        leerPosVector(listaSockets, i, &sacado);
        if(sacado.fd == mensajero) //que no se lo mande a si mismo
            continue;
        if(enviarMensaje(msjFinal, sacado.fd, listaSockets, clientes, i) == MENSAJE_INVALIDO)
        {
            enviarMensaje(RED "[servidor]El mensaje que quisiste enviar tenia un error"RESET, mensajero, listaSockets, clientes, -1);
            break; //si es invalido no se lo voy a poder mandara nadie
        }
    }
}

static void limpiar(ArrayDinamico * listaSockets)
{
    WSAPOLLFD sacado;
    //cerrar todos los sockets
    for(int i = 0; i<getSize(listaSockets);i++) //aca si que desde el 0 pq tambien quiero matar mi socket
    {
        leerPosVector(listaSockets, i, &sacado);
        closesocket(sacado.fd);
    }
    //borrar vector
    destruirVector(listaSockets);
}

static int procesarComando(SOCKET mensajero, const char * msj, ArrayDinamico * listaSockets, ArrayDinamico* clientes)
{
    if(strncmp(msj, "/count", 7) == 0) //devolver al que mando el mensaje la cantidad de personas en la sala
    {
        char rta[MAX_TAM_MSJ];
        snprintf(rta, MAX_TAM_MSJ, "[Servidor] En la sala hay %d participantes actualmente", getSize(listaSockets)-1); //-1 x el socket para interrumpir
        enviarMensaje(rta, mensajero, listaSockets, clientes, -1);
        return 1; //era un comando
    }
    if(strncmp(msj, "/list", 6) == 0) //devolver al que mando el mensaje las personas en la sala
    {
        char rta[MAX_TAM_MSJ] = "";
        strcat(rta, "[Servidor] los participantes actuales son: \\n");
        for(int i = 1; i<getSize(clientes); i++)
        {
            Cliente c;
            leerPosVector(clientes, i, &c);
            strcat(rta, c.nombre);
            strcat(rta, "\\n");
        }
        enviarMensaje(rta, mensajero, listaSockets, clientes, -1);
        return 1; //era un comando
    }
    if(strncmp(msj, "/quit", 6) == 0)
    {
        WSAPOLLFD tmp;
        Cliente cli;
        int pos = getPos(listaSockets, &mensajero, comparar);
        //no verifico -1 pq no deberia pasar nunca que el socket no este en la lista de sockets
        sacarPosVector(clientes, pos, &cli);
        sacarPosVector(listaSockets, pos, &tmp);
        char aviso[MAX_TAM_MSJ];
        sprintf(aviso, "%s abandono el chat", cli.nombre);
        enviarAviso(aviso, listaSockets, clientes); //enviar aviso de que se fue
        closesocket(tmp.fd);
        return 1;
    }
    return 0;
}

static void *salaEspera(void * arg)
{
    //desempaquetar los datos recibidos por 1 struct
    DatosSalaEspera* datos = (DatosSalaEspera*)arg;
    ArrayDinamico* clientes = datos->clientes;
    ArrayDinamico* listaSockets = datos->listaSockets;
    SOCKET sktInterrumpir = datos->sktInterrumpir;
    SOCKET servidor = datos->sktServer;
    ArrayDinamico espera;
    if(!crearVector(&espera, sizeof(WSAPOLLFD), 30))
    {
        puts(RED "Error al crear sala de espera" RESET);
        limpiarTodo(clientes, listaSockets, &espera, NULL);
        exit(1); //cierro todo el programa
    }
    ArrayDinamico clientesEspera;
    if(!crearVector(&clientesEspera, sizeof(Cliente), 30))
    {
        puts(RED "Error al crear sala de espera" RESET);
        limpiarTodo(clientes, listaSockets, &espera, &clientesEspera);
        exit(1); //cierro todo el programa
    }
    Cliente padding;
    strcpy(padding.nombre, "padding");
    strcpy(padding.ip, "padding");
    agregarVector(&clientesEspera, &padding); //agregar padding pq la pos 0 de espera es el servidor
    //el proceso es que si hay algo nuevo en server, lo agrego al vector de sockets de los cuales hago poll()
    //si recibo un mensaje el cual no es correcto o lo que sea lo mato
    //crear vector de gente que quiere entrar
    WSAPOLLFD pollStruct;
    pollStruct.fd = servidor;  //socket en el q escucha el server
    pollStruct.events = POLLRDNORM;//si hay datos para leer
    pollStruct.revents = 0; //inicializo en 0, osea sin salida
    agregarVector(&espera, &pollStruct);
    WSAPOLLFD* pfds = (WSAPOLLFD *)espera.info;
    struct sockaddr_in cliente;
    while(1)
    {
        int eventos = WSAPoll(pfds, getSize(&espera), -1); //espera bloqueante infinita
        if (eventos == SOCKET_ERROR) //si da -1 es pq hubo un error, que lo muestre
        {
            printf("WSAPoll error: %d\n", WSAGetLastError());
            break;
        }
        if (eventos <= 0)
            continue;
        //si hubo algun evento y este es justo del 0 (socket del servidor) y es de tipo pidiendo conexion
        if(pfds[0].revents & POLLRDNORM)
        {
            puts("nuevo cliente");
            int tam = sizeof(cliente);
            SOCKET nuevoCliente = accept(servidor, (struct sockaddr*)&cliente, &tam);
            if(nuevoCliente != INVALID_SOCKET)
            {
                WSAPOLLFD nuevo;
                nuevo.fd = nuevoCliente;
                nuevo.events = POLLRDNORM;
                nuevo.revents = 0;
                agregarVector(&espera, &nuevo); //agrego el socket a la lista de espera
                Cliente cNuevo;
                cNuevo.estadoActual = 0; //recien aceptado
                obtenerIpV4String((struct sockaddr*)&cliente, cNuevo.ip, 16);
                agregarVector(&clientesEspera, &cNuevo);

            }

            eventos--;
            pfds = (WSAPOLLFD *)espera.info; //por si realloc movio el bloque
        }
        size_t total = getSize(&espera);
        size_t i = 1; //desde el 1 pq el 0 no es cliente
        while(i < total && eventos > 0) //mientras haya eventos y queden sin revisar
        {
            if (pfds[i].revents != 0)
            {
                eventos--;
                if(pfds[i].revents & (POLLERR | POLLHUP)) //si hay algun error en el socket sacarlo
                {
                    puts("error en socket, cerrando");
                    closesocket(pfds[i].fd);
                    WSAPOLLFD sacado;
                    Cliente c;
                    sacarPosVector(&espera, i, &sacado);
                    sacarPosVector(&clientesEspera,i, &c);
                    pfds = (WSAPOLLFD *)espera.info;
                    total = getSize(&espera);
                    continue; //no incrementar i pq el ultimo elemento paso a la posicion i
                }

                if(pfds[i].revents & POLLRDNORM) //si hay un mensaje
                {
                    Cliente cSacado;
                    char aux[33];
                    puts("mensaje recibido");
                    int pasoConexion = procesarSolicitudUnirse(pfds[i].fd, &espera, &clientesEspera);
                    if(pasoConexion == MATAR_CONEXION) //si no paso, sacarlo
                    {
                        //enviarMensaje(RED "[Servidor] Intento de conexion invalido" RESET, pfds[i].fd);
                        closesocket(pfds[i].fd);
                        WSAPOLLFD sacado;
                        sacarPosVector(&espera, i, &sacado);
                        sacarPosVector(&clientesEspera, i, &cSacado);
                        pfds = (WSAPOLLFD *)espera.info;
                        total = getSize(&espera);
                        continue; //el ultimo elemento ahora esta en i
                    }/*
                    if(pasoConexion == ESPERANDO_NOMBRE)
                    {
                        enviarMensaje("[Servidor] use /log nombre para iniciar sesion, el nombre es de maximo 32 caracteres", pfds[i].fd, &espera, &clientesEspera, i);
                    }*/
                    if(pasoConexion == CONFIRMADO)
                    {
                        //sacarlo del poll
                        send(sktInterrumpir, "s", 2, 0);
                        //si paso hay que sacarlo de aca de espera y ponerlo en el otro poll
                        pthread_mutex_lock(&lock); //pido bloqueo el hilo de reenvio para poder ponerlo
                        //agregarlo al vector del oto hilo
                        WSAPOLLFD nuevo;
                        nuevo.fd = pfds[i].fd;
                        nuevo.events = POLLRDNORM;
                        nuevo.revents = 0;
                        agregarVector(listaSockets, &nuevo);
                        enviarMensaje("[Servidor] Conexion exitosa, entrando al servidor", nuevo.fd, &espera, &clientesEspera, i);

                        sacarPosVector(&clientesEspera, i, &cSacado); //sacar del de clientes de aca y agregar al del otro hilo
                        agregarVector(clientes, &cSacado);
                        pthread_mutex_unlock(&lock);//desbloqueo
                        send(sktInterrumpir, "s", 2, 0);//aviso por si entro de vuelta a lectura
                        //sacarlo del vecto de este
                        WSAPOLLFD sacado;
                        sacarPosVector(&espera, i, &sacado);

                        pfds = (WSAPOLLFD *)espera.info;
                        total = getSize(&espera);
                    }
                    continue;
                }
            }
            i++;
        }
    }
    limpiarTodo(clientes, listaSockets, &espera, &clientesEspera);
    return NULL;
}


//validar null
static void limpiarTodo(ArrayDinamico * clientes, ArrayDinamico * listaSockets, ArrayDinamico * espera, ArrayDinamico * clientesEspera)
{
    limpiar(listaSockets);
    limpiar(espera);
    destruirVector(clientes);
    destruirVector(clientesEspera);
    WSACleanup();
}

int obtenerIpV4String(const struct sockaddr *addr, char *ipBuf, size_t tamBuf)
{
    const struct sockaddr_in *sa4 = (const struct sockaddr_in *)addr;
    return inet_ntop(AF_INET, &(sa4->sin_addr), ipBuf, (socklen_t)tamBuf) != NULL;
}


int comparar(void * wsa, void * socket) //solo confiable para saber si son iguales el socket y el socket guardado en wsa
{
    WSAPOLLFD * w = (WSAPOLLFD*)wsa;
    SOCKET * s = (SOCKET*)socket;
    return w->fd == *s ? 0 : 1; //0 si son iguales, 1 sino
}

static void enviarAviso(const char * msj, ArrayDinamico * listaSockets, ArrayDinamico * clientes)
{
    WSAPOLLFD sacado;
    char msjFinal[MAX_TAM_MSJ];
    //buscar nombre de forma super ineficiente

    snprintf(msjFinal, MAX_TAM_MSJ -1, "[Servidor] %s", msj);
    for(int i = 1; i<getSize(listaSockets);i++) //arranca desde 1 pq el 0 es el servidor propio
    {
        leerPosVector(listaSockets, i, &sacado);
        if(enviarMensaje(msjFinal, sacado.fd, listaSockets, clientes, i) == MENSAJE_INVALIDO)
        {
            break; //si es invalido no se lo voy a poder mandara nadie
        }
    }
}

/*
    pasos:
    1) recibir su clave de diffie hellman, si tiene algun error cerrar conexion
    2) generar clave de diffie hellman, enviarsela
    3) derivar secreto
    4) generar clave
    5) recibir "ok" escrito desde el cliente
    6) si el ok esta bien entonces devuelvo 1
*/
//solo da algo no igual a 1 si hay que sacarlo (mensaje invalido, algo incorrecto)
static int procesarSolicitudUnirse(SOCKET emisor, ArrayDinamico * sockets, ArrayDinamico * clientes)
{
    char msjRecibido[MAX_TAM_MSJ];
    unsigned char *msjEnviar = NULL;


    int pos = getPos(sockets, &emisor, comparar);
    Cliente c;
    leerPosVector(clientes, pos, &c);
    switch(c.estadoActual)
    {
        case 0: //recien se conecta, tiene que mandar una key valida
            unsigned char pub_cliente_raw[DH_RAW_LEN];
            puts("esperando key...");
            uint32_t len_recibido = 0;
            //recibir datos crudos en binario
            if(recibir_frame(emisor, pub_cliente_raw, sizeof(pub_cliente_raw), &len_recibido) != 0 || len_recibido != DH_RAW_LEN)
            {
                return MATAR_CONEXION;
            }

            //convertir los datos crudos a una llave EVP_PKEY
            EVP_PKEY *key_cliente = dh_raw256_a_pub_key(pub_cliente_raw);
            if (!key_cliente)
            {
                return MATAR_CONEXION;
            }

            //generar llave del servidor, pasarla a crudo y enviarla
            EVP_PKEY *key_servidor = NULL;
            if(enviar_clave_publica_dh(emisor, &key_servidor) != 0)
            {
                EVP_PKEY_free(key_cliente);
                return MATAR_CONEXION;
            }

            //derivar secreto compartido
            size_t tam_sec = 0;
            char *sec = derivarSecreto(key_servidor, key_cliente, &tam_sec);
            EVP_PKEY_free(key_servidor);
            EVP_PKEY_free(key_cliente);

            if (!sec)
            {
                return MATAR_CONEXION;
            }
            //generar clave
            generarClave(sec, tam_sec, c.claveAes);
            OPENSSL_free(sec);
            //pasar de estado
            c.estadoActual = 1;
            pisarPos(clientes, pos, &c);

            return ESPERANDO_CONFIRMACION;
        break;
        case 1: //tiene que enviar un "ok" cifrado con la clave
            puts("esperando ok...");
            uint32_t lenFrame = 0;
            if (recibir_frame(emisor, (unsigned char *)msjRecibido, sizeof(msjRecibido), &lenFrame) != 0)
                return MATAR_CONEXION;

            unsigned char textoPlano[MAX_TAM_MSJ];
            int lenPlano = aes_descifrar(c.claveAes, (unsigned char *)msjRecibido, (int)lenFrame, textoPlano);
            if (lenPlano < 0 || lenPlano >= MAX_TAM_MSJ)
                return MATAR_CONEXION;
            textoPlano[lenPlano] = '\0';

            if (strncmp((char *)textoPlano, "ok", 3) != 0)
                return MATAR_CONEXION;

            c.estadoActual = 2;
            pisarPos(clientes, pos, &c);
            return ESPERANDO_NOMBRE;
        break;
        case 2: //tenemos que descifrar y agarrar el nombre o matar la conexion si no es valido
            puts("esperando nombre...");
            lenFrame = 0;
            if (recibir_frame(emisor, (unsigned char *)msjRecibido, sizeof(msjRecibido), &lenFrame) != 0 || lenFrame == 0)
                return MATAR_CONEXION;

            lenPlano = aes_descifrar(c.claveAes, (unsigned char *)msjRecibido, (int)lenFrame, textoPlano);
            if (lenPlano <= 0 || lenPlano >= MAX_TAM_MSJ)
                return MATAR_CONEXION;
            textoPlano[lenPlano] = '\0';

            const char prefijo[] = "/log ";
            size_t lenPrefijo = sizeof(prefijo) - 1;
            if (strncmp((char *)textoPlano, prefijo, lenPrefijo) != 0)
                return MATAR_CONEXION;

            const char *inicioNombre = (char *)textoPlano + lenPrefijo;
            size_t lenNombre = strlen(inicioNombre);
            if (lenNombre == 0 || lenNombre > MAX_NOMBRE)
                return MATAR_CONEXION;

            for (size_t i = 0; i < lenNombre; i++) {
                unsigned char ch = (unsigned char)inicioNombre[i];
                if (ch <= 32 || ch == 127)
                    return MATAR_CONEXION;
            }

            c.estadoActual = 3;
            memcpy(c.nombre, inicioNombre, lenNombre + 1);
            pisarPos(clientes, pos, &c);
            return CONFIRMADO;
        break;
    }
    return MATAR_CONEXION;
}

int enviar_clave_publica_dh(SOCKET skt, EVP_PKEY **out_key_priv_pub)
{
    EVP_PKEY *key_servidor = generarLlaveDH();
    if(!key_servidor)
    {
        printf("Error generando clave DH del servidor\n");
        return -1;
    }

    unsigned char pub_raw[DH_RAW_LEN];
    if(!dh_pub_a_raw256(key_servidor, pub_raw)) {
        printf("Error convirtiendo EVP_PKEY a raw de 256 bytes\n");
        EVP_PKEY_free(key_servidor);
        return -1;
    }

    //enviar con eso de mandar x partes
    if(enviar_frame(skt, pub_raw, DH_RAW_LEN) != 0)
    {
        fprintf(stderr, "Error enviando clave publica DH por socket\n");
        EVP_PKEY_free(key_servidor);
        return -1;
    }

    //guardar key del servidor para derivar secreto
    *out_key_priv_pub = key_servidor;
    return 0;
}























