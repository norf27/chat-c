import 'mensajes.dart';
import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';
class VistaIP extends StatelessWidget
{
  const VistaIP({super.key});

  @override
  Widget build(BuildContext context)
  {
    return Scaffold
    (
      appBar: AppBar(backgroundColor: Color.fromARGB(255, 24, 30, 37) ,title: Text("Sahur server", style: TextStyle(color: Color(0xFFE6EDF3))), actions: [const CircleAvatar(radius: 20, backgroundImage: AssetImage('assets/images/sahur.PNG'),), const SizedBox(width: 50,)],),
      backgroundColor: Color(0xFF121820),
      body: Center
        (
          child: IngresoParametros()
        )
    );
  }
}

class IngresoParametros extends StatefulWidget
{
  const IngresoParametros({super.key});
  @override
  State<StatefulWidget> createState () => _IngresoParametros();
}

class _IngresoParametros extends State<IngresoParametros>
{
  final controladorTextoIP1 = TextEditingController();
  final controladorTextoIP2 = TextEditingController();
  final controladorTextoIP3 = TextEditingController();
  final controladorTextoIP4 = TextEditingController();
  final controladorPuerto = TextEditingController();
  final controladorNombre = TextEditingController();
  final _focusIP1 = FocusNode();
  final _focusIP2 = FocusNode();
  final _focusIP3 = FocusNode();
  final _focusIP4 = FocusNode();
  final _focusPuerto = FocusNode();
  final _focusNombre = FocusNode();
  @override void dispose()
  {
    controladorTextoIP1.dispose();
    controladorTextoIP2.dispose();
    controladorTextoIP3.dispose();
    controladorTextoIP4.dispose();
    controladorPuerto.dispose();
    _focusIP1.dispose();
    _focusIP2.dispose();
    _focusIP3.dispose();
    _focusIP4.dispose();
    _focusPuerto.dispose();
    super.dispose();
  }
  late final Widget _ip1 = Expanded(child: TextField(focusNode: _focusIP1, decoration: InputDecoration(border: OutlineInputBorder(), counterText: '', isDense: true), controller: controladorTextoIP1, maxLength: 3, keyboardType: TextInputType.number, inputFormatters: <TextInputFormatter>[FilteringTextInputFormatter.digitsOnly], style: TextStyle(color: Color(0xFFE6EDF3)), textInputAction: TextInputAction.next, onSubmitted: (_) => FocusScope.of(context).requestFocus(_focusIP2),));
  late final Widget _ip2 = Expanded(child: TextField(focusNode: _focusIP2,decoration: InputDecoration(border: OutlineInputBorder(), counterText: '', isDense: true), controller: controladorTextoIP2, maxLength: 3, keyboardType: TextInputType.number, inputFormatters: <TextInputFormatter>[FilteringTextInputFormatter.digitsOnly], style: TextStyle(color: Color(0xFFE6EDF3)), textInputAction: TextInputAction.next, onSubmitted: (_) => FocusScope.of(context).requestFocus(_focusIP3)));
  late final Widget _ip3 = Expanded(child: TextField(focusNode: _focusIP3,decoration: InputDecoration(border: OutlineInputBorder(), counterText: '', isDense: true), controller: controladorTextoIP3, maxLength: 3, keyboardType: TextInputType.number, inputFormatters: <TextInputFormatter>[FilteringTextInputFormatter.digitsOnly], style: TextStyle(color: Color(0xFFE6EDF3)), textInputAction: TextInputAction.next, onSubmitted: (_) => FocusScope.of(context).requestFocus(_focusIP4)));
  late final Widget _ip4 = Expanded(child: TextField(focusNode: _focusIP4,decoration: InputDecoration(border: OutlineInputBorder(), counterText: '', isDense: true), controller: controladorTextoIP4, maxLength: 3, keyboardType: TextInputType.number, inputFormatters: <TextInputFormatter>[FilteringTextInputFormatter.digitsOnly], style: TextStyle(color: Color(0xFFE6EDF3)), textInputAction: TextInputAction.next, onSubmitted: (_) => FocusScope.of(context).requestFocus(_focusPuerto)));
  @override
  Widget build(BuildContext context)
  {
    return Padding
    (
    padding: EdgeInsets.all(5),
    child: Column
            (
              spacing: 12,
              mainAxisAlignment: MainAxisAlignment.center,
              children:
                [
                  Text("Ingrese la IP del servidor: ", style: TextStyle(color: Color(0xFFE6EDF3))),
                  ConstrainedBox
                    (
                      constraints: const BoxConstraints(maxWidth: 500),
                      child: Padding
                        (
                          padding: const EdgeInsets.symmetric(horizontal: 16),
                          child: Row
                          (
                            mainAxisAlignment: MainAxisAlignment.center,
                            children: 
                            [
                              _ip1,
                              Text(".", style: TextStyle(color: Color(0xFFE6EDF3), fontSize: 40)),
                              _ip2,
                              Text(".", style: TextStyle(color: Color(0xFFE6EDF3), fontSize: 40)),
                              _ip3,
                              Text(".", style: TextStyle(color: Color(0xFFE6EDF3), fontSize: 40)),
                              _ip4
                            ],
                          ),
                        )
                    ),
                  Text("Ingrese el numero de puerto:", style: TextStyle(color: Color(0xFFE6EDF3))),
                  SizedBox(width: 150, child: TextField(focusNode: _focusPuerto,decoration: InputDecoration(border: OutlineInputBorder(), counterText: '',), controller: controladorPuerto, maxLength: 5, keyboardType: TextInputType.number, inputFormatters: <TextInputFormatter>[FilteringTextInputFormatter.digitsOnly], style: TextStyle(color: Color(0xFFE6EDF3)), textInputAction: TextInputAction.next, onSubmitted: (_) => FocusScope.of(context).requestFocus(_focusNombre))),
                  Text("Ingrese el nombre con el que conectarse:", style: TextStyle(color: Color(0xFFE6EDF3))),
                  SizedBox(width: 150, child: TextField(focusNode: _focusNombre,decoration: InputDecoration(border: OutlineInputBorder(), counterText: '',), controller: controladorNombre, maxLength: 32, style: TextStyle(color: Color(0xFFE6EDF3)), textInputAction: TextInputAction.done)),
                  ElevatedButton
                    (
                      style: ElevatedButton.styleFrom(textStyle: TextStyle(color: Color(0xFFE6EDF3))),
                      onPressed: () async
                        { //agregar prints para agarrar el texto de cada uno(dps verificarlo como valido o no) y ver de poner el maximo
                          try
                          {
                            final (int, int, int, int) ip = (int.parse(controladorTextoIP1.text), int.parse(controladorTextoIP2.text), int.parse(controladorTextoIP3.text), int.parse(controladorTextoIP4.text));
                            final puerto = int.parse(controladorPuerto.text);
                            final nombre = controladorNombre.text;
                            _validarIntento(ip, puerto, nombre);
                            Navigator.push(context, MaterialPageRoute<void> (builder: (context) => VistaMensajes(ip: ip, puerto: puerto, nombre: nombre)));
                          }
                          catch (msj) 
                          {
                            await mostrarError(context, mensaje: msj.toString(), titulo: "Ocurrio un error");
                          }

                          
                        },
                      child: Text("pasar a mensajes")
                    ),
                ],
              )
    );
  }
  void _validarIntento((int, int, int, int) ip, int puerto, String? nombre)
  {
    final (n1,n2,n3,n4) = ip;
    String error = "";
    if(n1 < 0 || n1 > 255)
    {
      error += "\nEl primer campo($n1) es invalido";
    }
    if(n2 < 0 || n2 > 255)
    {
      error += "\nEl segundo campo($n2) es invalido";
    }
    if(n3 < 0 || n3 > 255)
    {
      error += "\nEl tercer campo($n3) es invalido";
    }
    if(n4 < 0 || n4 > 255)
    {
      error += "\nEl cuarto campo($n4) es invalido";
    }
    if(puerto <= 0 || puerto > 65535)
    {
      error += "\nEl puerto($puerto) es invalido";
    }
    if(nombre == null || nombre.trim() == '')
    {
      error += "\nEl nombre es invalido";
    }
    if(error != "")
    {
      throw RangeError(error);
    }
  }
  //funcion choreada para mostrar error
  Future<void> mostrarError(BuildContext context, {required String mensaje, String titulo = 'Error de conexión'}) async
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
}
