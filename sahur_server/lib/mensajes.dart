import 'package:material_ui/material_ui.dart';
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:cipherlib/cipherlib.dart';
import 'dart:typed_data';
import 'package:hashlib/hashlib.dart';
import 'package:convertlib/convertlib.dart';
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
  late ResultadoHandshake _resultado;
  final StreamController<List<int>> _streamController = StreamController<List<int>>();
  late final Stream<List<int>> _streamCompartido = _streamController.stream.asBroadcastStream();
  Future<void> conectar((int, int, int, int) ip, int puerto, String nombre) async 
  {
    final host = '${ip.$1}.${ip.$2}.${ip.$3}.${ip.$4}';
    final socket = await Socket.connect(host, puerto, timeout: const Duration(seconds: 10));
    _socket = socket;

    socket.listen(
      (chunk) {
        if (!_streamController.isClosed) _streamController.add(chunk);
      },
      onError: (Object err) {
        if (!_streamController.isClosed) _streamController.addError(err);
      },
      onDone: () {
        if (!_streamController.isClosed) unawaited(_streamController.close());
      },
    );

    final lector = LectorFramesTcp();
    _resultado = await realizarHandshake(
      usarFramingEnChat: true,
      socket: socket,
      lector: lector,
      stream: _streamCompartido,
      cipherlib: CipherLibAdapter(),
      nombreUsuario: nombre,
    );

    unawaited(_leerLineas(socket, _streamCompartido, lector, _resultado, nombre));
  }
  Future<void> _leerLineas(Socket socket,Stream<List<int>> stream,LectorFramesTcp lector,ResultadoHandshake resultado,String nombre,) async 
  {
    Future<void> procesarFrameCifrado(Uint8List frame) async 
    {
      final linea = descifrarTextoAesGcm(resultado.claveAes, frame);
      final limpia = linea.replaceAll('\\n', '\n').trimRight();
      String hora = limpia.substring(1, 8); // queda hora sin los []
      String sinHora = limpia.substring(10); // queda solo [nombre]mensaje...
      int inicio_nombre = sinHora.indexOf("[");
      int fin_nombre = sinHora.indexOf("]");
      String mensajero = sinHora.substring(inicio_nombre + 1, fin_nombre);
      String plano = sinHora.substring(fin_nombre + 1);
      if (mensajero == "Servidor") {
        controlador.agregarAviso(plano);
      } else {
        controlador.agregarMensaje(false, "$mensajero\n$plano", hora);
      }
    }

    try {
      for (final frame in resultado.framesSobrantes) {
        await procesarFrameCifrado(frame);
      }

      await for (final chunk in stream) {
        final frames = lector.push(chunk);
        for (final frame in frames) {
          await procesarFrameCifrado(frame);
        }
      }
      controlador.agregarAviso("Servidor cerró la conexión");
    } catch (e) {
      if (_socket != null) {
        controlador.agregarAviso("Error de socket: $e");
      }
    } finally {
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
  Future<void> enviar(String texto, {bool usarFramingEnChat = true}) async {
    final socket = _socket;
    if (socket == null) {
      controlador.agregarAviso("No estas conectado");
      return;
    }

    try {
      final cifrado = cifrarTextoAesGcm(_resultado.claveAes, texto);
      if (usarFramingEnChat) {
        await enviarFrame(socket, cifrado);
      } else {
        socket.add(cifrado);
        await socket.flush();
      }
    } catch (e) {
      if (_socket != null) {
        controlador.agregarAviso("Error al enviar mensaje: $e");
      }
    }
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


class LectorFramesTcp 
{
  final BytesBuilder _buffer = BytesBuilder(copy: false); //acumulador de bytes

  List<Uint8List> push(List<int> chunk) //agregar un nuevo fragmento a la lista y devuelve los que ya se pueden extraer
  {
    _buffer.add(chunk);
    final bytes = _buffer.toBytes();
    final frames = <Uint8List>[];

    var offset = 0;
    while (bytes.length - offset >= 4)
    {
      final view = ByteData.sublistView(bytes, offset, offset + 4);
      final len = view.getUint32(0, Endian.big); // igual que ntohl(net_len)

      if (len == 0 || len > 1024 * 1024) 
      {
        throw FormatException('Tamaño de frame inválido: $len');
      }
      if (bytes.length - offset < 4 + len) 
      {
        break; // frame incompleto: esperar más chunks TCP
      }

      frames.add(Uint8List.fromList(bytes.sublist(offset + 4, offset + 4 + len)));
      offset += 4 + len;
    }

    _buffer.clear();
    if (offset < bytes.length) 
    {
      _buffer.add(bytes.sublist(offset)); // conservar resto parcial
    }
    return frames;
  }
}

Future<void> enviarFrame(Socket socket, Uint8List payload) async
  {
    final frame = Uint8List(4 + payload.length); //pedir tamaño para un unico array, 4 de cabecera + tam de lo que quiero enviar
    final view = ByteData.sublistView(frame); //magia negra
    view.setUint32(0, payload.length, Endian.big); //escribe el tamaño en los primeros 4 bytes, igual que htonl(len) en C
    frame.setRange(4, frame.length, payload); //escribe los bytes dps de la cabecera

    socket.add(frame); //agrega al socket
    await socket.flush(); //espera hasta que ya este vacio el socket
  }

Uint8List cifrarTextoAesGcm(Uint8List claveAes, String texto, {List<int>? aad}) 
{
  final aes = AES(claveAes);
  try {
    final gcm = aes.gcm(); // nonceSize: 12, tagSize: 16 por defecto
    return gcm.sealString(texto, aad: aad, encoding: Charset.utf8);
  } finally {
    aes.dispose(); // limpia la tabla GHASH y el estado interno
  }
}

String descifrarTextoAesGcm(Uint8List claveAes, List<int> box, {List<int>? aad}) {
  final aes = AES(claveAes);
  try {
    final gcm = aes.gcm();
    return gcm.openString(box, aad: aad, encoding: Charset.utf8);
  } finally {
    aes.dispose();
  }
}

Uint8List derivarClaveAesDesdeSecreto(List<int> secretoDh256) {
  final digest = hkdf(
    secretoDh256,
    info: utf8.encode('dh-aes-key'),
    keyLength: 32,
  );
  return Uint8List.fromList(digest.bytes);
}
class ResultadoHandshake 
{
  final Uint8List claveAes;
  final List<Uint8List> framesSobrantes;

  ResultadoHandshake({required this.claveAes, this.framesSobrantes = const [],});
}
Future<ResultadoHandshake> realizarHandshake({
  required Socket socket,
  required LectorFramesTcp lector,
  required Stream<List<int>> stream,
  required dynamic cipherlib,
  required String nombreUsuario,
  bool usarFramingEnChat = true,
}) async 
{
  const dh = DH.ffdhe2048();

  //generar par DH propio
  final parCliente = dh.keygen();
  final pubClienteRaw = parCliente.publicKey; //ya viene en 256 bytes big-endian
  if (pubClienteRaw.length != dh.publicKeySize) 
  {
    throw StateError('Clave pública DH propia inválida: ${pubClienteRaw.length} bytes');
  }

  //enviar clave publica DH raw (256 bytes) con prefijo de 4 bytes big-endian
  await enviarFrame(socket, pubClienteRaw);

  //recibir clave publica DH binaria del servidor
  Uint8List? pubServidorRaw;
  final sobrantes = <Uint8List>[];
  //magia
  await for (final chunk in stream) {
    final frames = lector.push(chunk);
    for (final frame in frames) {
      if (pubServidorRaw == null) {
        pubServidorRaw = frame;
      } else {
        sobrantes.add(frame);
      }
    }
    if (pubServidorRaw != null) {
      break;
    }
  }

  if (pubServidorRaw == null || pubServidorRaw.length != dh.publicKeySize) 
  {
    throw StateError('Clave pública DH del servidor inválida: ${pubServidorRaw?.length ?? 0} bytes',);
  }

  //derivar secreto compartido
  final secretoDigest = dh.sharedSecret(parCliente.privateKey, pubServidorRaw);

  //pasar el secreto por tu KDF para obtener la clave AES-256 (igual que generarClave en C)
  final Uint8List claveAes = await cipherlib.derivarClaveAes(secretoDigest);

  // 7. Enviar "ok" y "/log <nombre>" cifrados con AES-256-GCM
  final okCifrado = await cipherlib.cifrarAesGcm(claveAes, 'ok');
  if (usarFramingEnChat) {
    await enviarFrame(socket, okCifrado);
  } else {
    socket.add(okCifrado);
    await socket.flush();
  }

  final logCifrado = await cipherlib.cifrarAesGcm(claveAes, '/log $nombreUsuario');
  if (usarFramingEnChat) {
    await enviarFrame(socket, logCifrado);
  } else {
    socket.add(logCifrado);
    await socket.flush();
  }

  return ResultadoHandshake(
    claveAes: claveAes,
    framesSobrantes: sobrantes,
  );
}
class CipherLibAdapter {
  Uint8List derivarClaveAes(HashDigest secretoDigest) {
    final digest = hkdf(
      secretoDigest.bytes,
      info: utf8.encode('dh-aes-key'),
      keyLength: 32,
    );
    return Uint8List.fromList(digest.bytes);
  }

  Uint8List cifrarAesGcm(Uint8List claveAes, String texto, {List<int>? aad}) {
    final aes = AES(claveAes);
    try {
      return aes.gcm().seal(utf8.encode(texto), aad: aad);
    } finally {
      aes.dispose();
    }
  }
}