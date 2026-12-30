import 'package:material_ui/material_ui.dart';
import 'dart:async';
import 'dart:convert';
import 'dart:io';
class VistaMensajes extends StatefulWidget
{
  const VistaMensajes({required this.ip, required this.puerto, required this.nombre, super.key});
  final (int, int, int, int) ip;
  final int puerto;
  final String nombre;
  @override
  State<VistaMensajes> createState() => _VistaMensajes();
}

class _VistaMensajes extends State<VistaMensajes>
{
  _VistaMensajes();
  bool cargando = true;
  String error = "";
  final ControladorChat _controller = ControladorChat();
  final _controllerEnvio = TextEditingController(); 
  final _scrollController = ScrollController();
  final _focusEnvio = FocusNode();
  late final SocketServer _conexion = SocketServer(_controller);
  @override
  void initState() //ejecuta solo al entrar al arbol de widgets
  {
    super.initState();
    _conectarServer(); //va a iniciar la conexion pero sigue de largo y por eso dibuja
  }
  @override
  Widget build(BuildContext context)
  {
    return Scaffold
    (
      backgroundColor: Color(0xFF121820),
      appBar: AppBar
      (
        backgroundColor: Color.fromARGB(255, 24, 30, 37),
        title: Text
          (
            "ip: ${widget.ip.$1}.${widget.ip.$2}.${widget.ip.$3}.${widget.ip.$4}:${widget.puerto}",
            style: TextStyle(color: Color(0xFFE6EDF3))
          ),
        leading: IconButton
          (
            icon: Icon(Icons.arrow_back_rounded, color: Color(0xFFE6EDF3)),
            tooltip: "Atras",
            onPressed: () => {Navigator.pop(context)},
          ),
      ),
      body: switch((cargando, error))
      {
        (true, _) => _pantallaCarga(context),
        (false, "") => _pantallaMensajes(context),
        (_, _) => Text("ocurrio un error", style: TextStyle(color: Color(0xFFE6EDF3)))
      }
    );
  }
  Future<void> _conectarServer() async
  {
    
    try
    {
      //espero a que devuelva
      await _conexion.conectar(widget.ip, widget.puerto, widget.nombre); //widget es para referenciar al dueño de este estado
      if (!mounted) return; //mounted es si esta en pantalla o no
      setState(() 
      {
        cargando = false;
      });
    }
    catch(msj)
    {
      setState(() 
      {
        cargando = false;
        error = msj.toString();
      });
      if (!mounted) return;
      await _mostrarError(context, mensaje: error);
    }
  }
  Widget _pantallaMensajes(BuildContext context)
  {
    return Stack
        (
          children: 
            [
              Positioned.fill
              (
                child: Container
                (
                  child: _mensajes(context)
                )
              ),
              Positioned
              (
                bottom: 15,
                left: 5,
                right: 5,
                child: _barraEnvio(context)
              )
            ],
        );
  }
  Widget _pantallaCarga(BuildContext context)
  {
    return Center(child: CircularProgressIndicator(color: Color(0xFFE6EDF3)),);
  }
  Future<void> _mostrarError(BuildContext context, {required String mensaje, String titulo = 'Error de conexión'}) async
  {
    return showDialog<void>
    (
      context: context,
      builder: (dialogContext) => AlertDialog(
        icon: const Icon(Icons.error_outline, color: Colors.redAccent),
        title: Text(titulo),
        content: Text(mensaje),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(dialogContext).pop(),
            child: const Text('Aceptar'),
          ),
        ],
      ),
    );
  }
  Widget _mensajes(BuildContext context)
  {
    return ListenableBuilder
                      (
                        listenable: _controller,
                        builder:
                        (
                          (_, _)
                          {
                            return SizedBox
                            (
                              width: double.infinity, 
                              child: 
                              SingleChildScrollView
                              (
                                controller: _scrollController,
                                padding: const EdgeInsets.fromLTRB(12, 12, 12, 105),
                                child: Column
                                (
                                  crossAxisAlignment: CrossAxisAlignment.stretch,
                                  children: List.of(_controller.mensajes),
                                ),
                              )
                            );
                          }
                        )
                      );
  }
  Widget _barraEnvio(BuildContext context)
  {
    return Row
    (
      crossAxisAlignment: CrossAxisAlignment.center,
      children: 
      [
        Expanded
        (
          child: TextField
          (
            focusNode: _focusEnvio,
            decoration: InputDecoration
            (
              counterText: '',
              border: OutlineInputBorder
              (
                borderRadius: BorderRadius.circular(24),
              ),
              fillColor: Color(0xFFE6EDF3),
              filled: true,
            ),
            controller: _controllerEnvio,
            maxLength: 8000,
            onSubmitted: (texto) => _enviarMensaje(),
          ),
        ),
        IconButton
        (
          icon: Icon(Icons.send, color: Color(0xFFE6EDF3)),
          iconSize: 45,
          onPressed: () => _enviarMensaje(),
        ),
      ],
    );
  }
  void _enviarMensaje()
  {
    String texto = _controllerEnvio.text;
    if (texto.trim() != "")
    {
      _conexion.enviar(texto); //enviar por socket
      _controller.agregarMensaje(true, texto, "??:??:??"); //mostrar en app, por ahora sin hora, dps se le agrega solo
      _controllerEnvio.clear();
      FocusScope.of(context).requestFocus(_focusEnvio);
      WidgetsBinding.instance.addPostFrameCallback( //agregar un callback dps de dibujar el fram frame
        (_) //este callback se ejecuta solo 1 vez, no es fijar algo que se ejecuta periodico dps de cada frame
        {
          if (!_scrollController.hasClients) return;
          _scrollController.jumpTo(_scrollController.position.maxScrollExtent);
        }
      );
    }
  }
}

class SocketServer
{
  SocketServer(this.controlador);
  final ControladorChat controlador;
  Socket? _socket; //socket en si

  Future<void> conectar((int, int, int, int) ip, int puerto, String nombre) async
  {
    final host = '${ip.$1}.${ip.$2}.${ip.$3}.${ip.$4}';
    await Future.delayed(const Duration(seconds: 2));
    final socket = await Socket.connect //conectar al socket
    (
      host,
      puerto,
      timeout: const Duration(seconds: 10),
    );
    _socket = socket;
    
    _leerLineas(socket, nombre); //iniciar lectura de lineas
  }
  Future<void> _leerLineas(Socket socket, String nombre) async
  {
    try
    {
      final lineas = socket.cast<List<int>>().transform(utf8.decoder).transform(const LineSplitter());//magia negra que recibe el mensaje
      await for (final linea in lineas)//esto de aca es el bucle que hace espera bloqueante(solo en esta funcion, no congela UI) cada vez que se recibe algo
      {
        final limpia = linea.replaceAll('\\n', '\n').trimRight();
        String hora = limpia.substring(1, 8); //queda hora sin los []
        String sinHora = limpia.substring(10);//queda solo [nombre]mensaje...
        int inicio_nombre = sinHora.indexOf("[");
        int fin_nombre = sinHora.indexOf("]");
        String mensajero = sinHora.substring(inicio_nombre+1,fin_nombre);
        String plano = sinHora.substring(fin_nombre+1);
        if(mensajero == "Servidor")
        {
          if(plano == " use /log nombre para iniciar sesion, el nombre es de maximo 32 caracteres")
          {
            enviar("/log $nombre");
          }
          else
          {
            controlador.agregarAviso(plano);
          }
          
        }
        else
        {
          controlador.agregarMensaje(false, "$mensajero: $plano", hora);
        }
        
      }
      controlador.agregarAviso("Servidor cerró la conexión");
    }
    catch (e)
    {
      if (_socket != null)
      {
        controlador.agregarAviso("Error de socket: $e");
      }
    }
    finally
    {
      _socket = null;
    }
  }
  void desconectar()
  {
    final socket = _socket;
    _socket = null;
    socket?.destroy();
    controlador.agregarAviso("Desconectado del chat");
  }
  void enviar(String texto)
  {
    if(_socket == null)
    {
      controlador.agregarAviso("No estas conectado");
      return;
    }
    _socket?.write(texto);
  }
}

class ControladorChat extends ChangeNotifier
{
  List<Widget> mensajes = [];

  void agregarMensaje(bool propio, String mensaje, String hora)
  {
    final ahora = DateTime.now();
    final ahoraTxt = "${ahora.hour.toString()}:"+"${ahora.minute.toString()}:"+"${ahora.second.toString()}";
    String horaMsj = switch(propio)
    {
      true => ahoraTxt,
      false => hora //si es recibido y tiene todo sacala del msj
    };
  
    mensajes.add
    (
      BurbujaMensaje(texto: mensaje, esPropio: propio, esAviso: false, hora: horaMsj)
    );
    notifyListeners();
  }
  void agregarAviso(String aviso)
  {
    mensajes.add
    (
      BurbujaMensaje(texto: aviso, esPropio: false, esAviso: true)
    );
    notifyListeners();
  }
}

class BurbujaMensaje extends StatelessWidget
{
  const BurbujaMensaje
  ({
    required this.texto,
    required this.esPropio,
    required this.esAviso,
    this.hora,
    super.key,
  });
  final String texto;
  final bool esPropio;
  final bool esAviso;
  final String? hora;
  @override
  Widget build(BuildContext context) 
  {
    //tamaño maximo de la burbuja
    final maxWidth = switch(esAviso)
    {
      true => MediaQuery.sizeOf(context).width * 0.85, //si es aviso 85% del ancho de la pantalla
      false => MediaQuery.sizeOf(context).width * 0.7 //sino 0.7
    };

    final colorFondo = switch((esAviso, esPropio))
    {
      (true, _) => const Color.fromARGB(255, 79, 179, 212), //si es aviso
      (_, true) => const Color.fromARGB(255, 74, 187, 145), //si es propio
      (_, false) => const Color.fromARGB(255, 56, 121, 190) //si es recibido
    };

    final colorTexto = esAviso ? const Color(0xFF0B1922): const Color(0xFFE6EDF3);
    final alineacion = switch((esAviso, esPropio))
    {
      (true, _) => Alignment.center, //si es aviso al centro
      (false, false) => Alignment.centerLeft, //ajeno a la izq
      (false, true) => Alignment.centerRight //propio a la derecha
    };
    final radio = esAviso ? BorderRadius.circular(14) //si es aviso todo circular
        : BorderRadius.only( //si es mensaje
            topLeft: const Radius.circular(16),
            topRight: const Radius.circular(16),
            bottomLeft: Radius.circular(esPropio ? 16 : 4), //si es propio que se estire mas para la izquierda
            bottomRight: Radius.circular(esPropio ? 4 : 16), //si es recibido que se estire mas para la derecha
          );

    return Align
    (
      alignment: alineacion,
      child: ConstrainedBox
      (
        constraints: BoxConstraints(maxWidth: maxWidth),
        child: Container
        (
          margin: const EdgeInsets.symmetric(vertical: 4),
          padding: EdgeInsets.symmetric
          (
            horizontal: esAviso ? 14 : 12,
            vertical: esAviso ? 6 : 8,
          ),
          decoration: BoxDecoration
          (
            color: colorFondo,
            borderRadius: radio,
          ),
          child: Column
          (
            crossAxisAlignment: esAviso ? CrossAxisAlignment.center : CrossAxisAlignment.end,
            mainAxisSize: MainAxisSize.min,
            children: 
            [
              Text
              (
                texto,
                textAlign: esAviso ? TextAlign.center : TextAlign.start,
                style: TextStyle(
                  color: colorTexto,
                  fontSize: esAviso ? 13 : 15,
                  fontWeight: esAviso ? FontWeight.w500 : FontWeight.normal,
                ),
                softWrap: true,
              ),
              if (!esAviso && hora != null) ...
              [
                const SizedBox(height: 2),
                Text(
                  hora!,
                  style: const TextStyle
                  (
                    color: Color.fromARGB(255, 11, 12, 12),
                    fontSize: 11,
                  ),
                ),
              ],
            ],
          ),
        ),
      ),
    );
  }
}