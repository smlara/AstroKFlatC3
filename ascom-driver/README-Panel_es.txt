AstroK Panel - driver ASCOM y aplicación de control
===================================================

QUÉ SE HA INSTALADO
-------------------
1. El driver ASCOM "AstroK Panel", para N.I.N.A. y otros programas
   compatibles con ASCOM (dispositivo CoverCalibrator).
2. La aplicación "AstroK Panel" (menú Inicio y, si lo elegiste,
   escritorio), para manejar y calibrar el panel sin otro programa.

USO EN N.I.N.A.
---------------
Equipo -> Panel de flats -> "AstroK Panel".
Pulsa el engranaje, elige el puerto COM (o pulsa Buscar), Aceptar y conecta.

Solo un programa puede usar el panel a la vez: si la aplicación está
conectada, desconéctala o ciérrala antes de conectar desde N.I.N.A.

LUZ Y TAPA
----------
- En la ventana el brillo va de 0 a 100 %, y cambia al momento si la luz
  está encendida. Encender con el brillo a 0 lo pone al 100 %. En los
  programas ASCOM va de 0 a 255.
- Con tapa, la luz solo se enciende con la tapa cerrada y parada. Al abrir
  se apaga sola, y al cerrar se queda apagada hasta que la enciendas.
- PARAR deja de mover la tapa. Su posición pasa a ser desconocida hasta
  que la abras o la cierres del todo.

CALIBRAR LA TAPA
----------------
Hay que hacerlo una vez; se guarda en el propio equipo.
1. Conecta desde la aplicación. Si es la primera vez, pulsa "Ir al centro"
   con la tapa libre: el servo irá de golpe.
2. Acércate poco a poco al punto de cierre con los botones y pulsa
   "Guardar como cerrada". No fuerces el servo contra el tope.
3. Haz lo mismo en el punto de apertura, con "Guardar como abierta".

La placa no detecta la posición real de la tapa: recuerda la última que se
le ordenó. Si la mueves a mano o se suelta un cable, no se entera.

ACTUALIZAR EL FIRMWARE
----------------------
En la aplicación, pestaña Firmware: "Buscar actualizaciones" consulta
astrok.eu y avisa si hay una versión nueva para tu panel. También
se puede grabar un fichero astrokpanel_*.bin con su nombre original. Si algo
falla a medias, el panel sigue con el firmware que tenía. La tapa no se mueve
y su calibración se conserva.

Un panel con firmware anterior a la 1.0.0 hay que grabarlo una vez por USB
con PlatformIO; después ya se actualiza desde aquí.

REQUISITOS
----------
- Windows con .NET Framework 4.8.1.
- ASCOM Platform 6 o posterior (https://ascom-standards.org) para el driver.
  La aplicación no la necesita.
- El panel conectado por USB. Al abrir el puerto, el equipo puede
  reiniciarse y tardar unos segundos en contestar; es normal. Buscar también
  puede reiniciar otros equipos ESP32-C3 que estén libres.

DESINSTALAR
-----------
Desde "Agregar o quitar programas" de Windows. También borra el registro del
driver en ASCOM. La calibración se conserva en el equipo.
