import 'package:material_ui/material_ui.dart';

class VistaMensajes extends StatelessWidget
{
  
  const VistaMensajes({required this.ip, required this.puerto, super.key});
  final (int, int, int, int) ip;
  final int puerto;
  @override
  Widget build(BuildContext context)
  {
    return Scaffold
    (
      appBar: AppBar
      (
        title: Text("parte de mensajes, con la ip: ${ip.$1}.${ip.$2}.${ip.$3}.${ip.$4}:$puerto"), 
        actions: 
          [
            ElevatedButton(onPressed: () => Navigator.pop(context), child: Text("ir para atras"))
          ],
      )
    );
  }
}