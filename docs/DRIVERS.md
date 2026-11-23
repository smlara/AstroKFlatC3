# Drivers propios del panel (ASCOM e INDI)

Diseño y plan de los drivers del panel AstroK. **Estado: solo documentado, nada implementado.**

Se llama **AstroK Panel** (la "P" de Panel en el logo; la "F" de Focuser ya esta ocupada por el enfocador). Mismo esquema que `..\AstroKRotadorEnfocador`: driver ASCOM + aplicacion independiente + instalador en Windows, driver INDI + `.deb` en Linux.

## Por que hace falta un driver propio

El ESP32-C3 no tiene USB-OTG: usa el periferico **USB Serial/JTAG**, que solo entrega datos si el host aserta **DTR** (y RTS; medido en AstroK: solo responde con DTR=1 y RTS=1). `System.IO.Ports.SerialPort` arranca con ambos a `false`, asi que los drivers serie genericos (incluido el que valia con el Nano) abren el puerto y no reciben nada. Ademas, el conector serie de INDI resetea el C3 al conectar. La solucion es la misma que en el rotador/enfocador: abrir el puerto a mano con `DtrEnable = true; RtsEnable = true`.

Abrir el puerto **resetea** el C3 (USB nativo): esperar ~300-400 ms y vaciar el buffer. Tras el reset el panel arranca en brillo 0 y encendido, asi que el driver no puede suponer que el estado sobrevive a una reconexion.

## Protocolo (Alnitak / Flat-Man, id 19)

Ya implementado en [src/Alnitak.cpp](../src/Alnitak.cpp). Comandos `>Cdatos` terminados en `\n`; respuestas `*Cidddd` terminadas en `\n`, 115200 8N1.

| Comando | Respuesta | Significado |
|---|---|---|
| `>P` | `*P19000` | Ping. **Sirve para identificar el equipo** (id 19) |
| `>S` | `*S19MLC` | Estado: M motor (0), L luz (0/1), C tapa (0). Ej. `*S19010` = luz encendida |
| `>L` | `*L19000` | Enciende (con el brillo guardado) |
| `>D` | `*D19000` | Apaga (conserva el brillo) |
| `>B###` | `*B19bbb` | Fija brillo 0-255 (`bbb` con ceros a la izquierda); fuera de rango: lo ignora y devuelve el actual |
| `>J` | `*J19bbb` | Lee el brillo |
| `>V` | `*V19001` | Version del protocolo (fija; no sigue a `FW_VERSION`) |

Particularidades que el driver debe respetar:

- Un comando desconocido **no recibe respuesta** (`default: break`): en la variante sin tapa (id 19) nunca enviar `>O`/`>C`; siempre timeout en la lectura.
- `>B` con luz apagada guarda el brillo pero no enciende. `>L` sin `>B` previo enciende a 0.
- El OLED y el encoder tocan el mismo estado: el driver debe **leer** (`>S`, `>J`) antes de fiarse de lo que cree, porque alguien puede girar el encoder.
- Firmware del C3: las respuestas cortas pueden quedarse retenidas en el USB nativo hasta que se escribe algo detras (visto en el rotador). Anadir `Serial.flush()` tras cada respuesta si el driver ve timeouts.
- Mismo protocolo que los Alnitak/Flat-Man comerciales: el driver podria conectar con uno de ellos; no es un problema, pero el sondeo por `>P` no distingue marcas.

## Variante con tapa (flip cover, servo)

Decision (2026-11-02): el panel puede llevar una tapa movida por un **servo**. Un jumper en la placa decide al arrancar si hay tapa; el mismo firmware sirve para las dos variantes.

- Sin tapa: id **19**, como ahora. Con tapa: id **99** (Flip-Flat). *A verificar contra la especificacion Alnitak antes de fijarlo.*
- Comandos nuevos (solo con tapa): `>O` abre (`*O99000`), `>C` cierra (`*C99000`). `>S` pasa a llevar motor y tapa: `*S99MLC`, con M = 0 parado / 1 moviendose, L = luz y C = tapa (0 desconocida, 1 cerrada, 2 abierta, 3 tiempo agotado). *Codigos de C a verificar.*
- El driver decide si hay tapa por el id de la respuesta a `>P` (`*P19000` o `*P99000`), sin configuracion del usuario.
- **Luz y tapa (decidido 2026-11-02)**:
  - Con la tapa abierta o en movimiento la luz esta **siempre apagada** y no se puede encender: `>L` se ignora (`>B` guarda el brillo pero no enciende).
  - Al recibir `>O` la luz se apaga antes de mover el servo.
  - Al cerrarse la tapa la luz **se queda apagada**, esperando un `>L` explicito; el brillo guardado se conserva.
  - El mismo bloqueo vale para el encoder/pulsador: no enciende la luz con la tapa abierta.
- **Parada de emergencia (decidido)**: obligatoria. Alnitak no tiene comando de parada, asi que es una **extension propia `>H`** (`*H99000`): corta los pulsos al servo, deja de enviarle pulsos (el servo queda sin fuerza; el corte de alimentacion con MOSFET en GPIO10 es opcional y no esta en el prototipo) y deja la tapa en estado "desconocida" (C=0) con la luz apagada. Un equipo Flip-Flat real ignora `>H` (sin respuesta), por eso el driver solo lo envia al detectar nuestro firmware (por ejemplo, version de `>V` o una respuesta a `>H`). Tambien para a mano: pulsar el encoder mientras la tapa se mueve. Tras una parada, el siguiente `>O`/`>C` mueve desde donde este.
- El servo no tiene realimentacion: la posicion es la ultima ordenada. Se guarda en flash, porque abrir el puerto reinicia el C3; un reinicio a mitad de movimiento deja la tapa en "desconocida". El servo no se mueve al arrancar y se suelta 0,5 s despues de llegar.
- Implementado en el firmware 0.2.0 y probado en placa con un servo de 270 grados (cerrada 2500 us, abierta 500 us); falta probar la parada con el encoder. Con tapa arranca con la luz apagada.
- **Calibracion** (extensiones propias): `>U1500` mueve el servo a ese pulso en us (500-2500); `>Q1` guarda la posicion actual como cerrada y `>Q2` como abierta; `>Q` lee. Las tres contestan `*Q99pulso,cerrada,abierta`. Sin calibrar, `>O`/`>C` no mueven y C pasa a 3.

## Identificacion del equipo (sondeo de puertos)

El rotador/enfocador sondea con `:DM#` (protocolo propio `:XX#`). El panel habla otro protocolo, asi que:

- Panel: `>P` -> `*P19000`. El enfocador/rotador **ignora** `>P` (timeout), y el panel ignora `:DM#`: cada app solo ve sus equipos, no hay choques.
- Filtrar solo puertos que cuelgan de USB (WMI, como `BuscadorEquipos.PuertosUsb`) y excluir los ya abiertos por otro programa.
- BLE y WiFi/Alpaca: **fuera de alcance** en el panel (el firmware no los tiene). Posible mejora futura.

## Driver ASCOM

Interfaz: **`ICoverCalibrator`** (la que usan N.I.N.A. y SGP para paneles de flats). Comprobar en el `ASCOM.DeviceInterfaces.dll` instalado si es `ICoverCalibratorV1` o `V2`.

| Miembro ASCOM | Mapeo |
|---|---|
| `Connected` | abre/cierra el puerto con DTR/RTS; handshake `>P` -> `*P19000`, si falla cierra y libera el puerto |
| `MaxBrightness` | 255 |
| `Brightness` | `>J` |
| `CalibratorState` | `>S`: luz 0 -> `Off`, luz 1 -> `Ready` (no hay estado `NotReady`: el cambio es inmediato) |
| `CalibratorOn(b)` | `>B<b>` y `>L` (brillo antes de encender, para no dar un fogonazo al brillo anterior) |
| `CalibratorOff()` | `>D` |
| `CoverState` | Sin tapa (id 19): `NotPresent`. Con tapa (id 99): del digito C de `>S` (`Closed`, `Open`, `Moving` si M=1, `Unknown`, `Error` si tiempo agotado) |
| `OpenCover()` / `CloseCover()` | Sin tapa: `MethodNotImplementedException`. Con tapa: `>O` / `>C` (asincronos; el cliente consulta `CoverState`) |
| `HaltCover()` | Sin tapa: no implementado. Con tapa: `>H` (extension propia, ver arriba); `CoverState` pasa a `Unknown` |
| `CalibratorOn(b)` con la tapa no cerrada | `InvalidOperationException` (ver semantica de la luz arriba) |
| `CalibratorChanging` / `CoverMoving` | `CalibratorChanging` = `false`; `CoverMoving` = M de `>S` |
| `Description`, `DriverInfo`, `DriverVersion`, `InterfaceVersion`, `Name`, `SupportedActions` | metadatos estandar; `Name` = "AstroK Panel" |

Estructura (copiando el esquema de `AstroKRotadorEnfocador\ascom-driver`):

```
ascom-driver/
  AstroKPanel.csproj           # DLL ASCOM.AstroK.CoverCalibrator.dll (COM, AnyCPU, net 4.8.1)
  AstroKPanelTool.csproj       # exe independiente (AstroKPanel.exe), define PANEL si hace falta
  CoverCalibrator.cs           # el driver (ICoverCalibrator), perfil ASCOM: puerto COM
  DeviceLink.cs                # transporte: SerialPort con DtrEnable/RtsEnable, >X -> *X, ReadTo("\n")
  BuscadorEquipos.cs           # PuertosUsb() + Sondear() con >P
  SetupDialogForm.cs           # ventana: puerto, conectar, brillo (slider), on/off, version
  StandaloneApp.cs             # Main() de la herramienta independiente
  Textos.cs + locales/es.json en.json   # i18n embebido, mismo mecanismo
  AssemblyInfo*.cs, AssemblyVersionInfo.cs, icono
  installer-panel.iss          # Inno Setup, registra con RegAsm 32 y 64 bits
  build.ps1                    # vswhere + MSBuild + ISCC, salida a ..\bin\
  README-Panel_es.txt / _en.txt   # lo que lee el usuario final (UTF-8 con BOM, CRLF)
```

Decisiones tomadas por analogia con el rotador (confirmar al implementar):

- **ProgID**: `ASCOM.AstroK.CoverCalibrator` (convencion ASCOM `ASCOM.<Marca>.<Tipo>`), nombre en el Chooser "AstroK Panel". GUID propio, nuevo.
- **Sin dependencia de ASCOM** en `DeviceLink`, `BuscadorEquipos` y la ventana: la herramienta independiente tiene que funcionar sin ASCOM Platform instalada.
- **Copiar, no compartir**: `DeviceLink`/`Textos`/`BuscadorEquipos` se copian y adaptan (los del rotador estan acoplados a `:XX#`, BLE y config JSON). Si despues se quiere unificar, es otro trabajo.
- Instalacion en `C:\Program Files (x86)\ASCOM\AstroKPanel\` (RegAsm `/codebase` graba ruta absoluta).
- Requisitos de build ya resueltos en esta maquina: ASCOM Platform 6 Developer Components, VS 2022 (MSBuild), .NET Framework 4.8.1 Developer Pack, Inno Setup 6.

### Pruebas ASCOM

1. Script Python de protocolo (`tools/probar_protocolo.py`, DTR/RTS a 1) contra la placa: los 7 comandos, rangos, `>B` apagado.
2. **ASCOM Conform** (Platform) con el driver de CoverCalibrator.
3. N.I.N.A.: Equipment -> Flat Device -> ASCOM -> AstroK Panel; asistente de flats (brillo vs. exposicion).
4. Reconexion, desenchufar el USB en caliente, puerto ocupado por otro programa.

## Driver INDI

Linux (KStars/Ekos, PINS). Clase `INDI::DefaultDevice` + `INDI::LightBoxInterface` (y `INDI::DustCapInterface` con tapa: park/unpark) (flat panels en INDI >= 2.0; el `.deb` del rotador ya se compila contra INDI 2.2.3 en la Raspberry).

```
indi-driver/
  CMakeLists.txt               # proyecto indi-astrok-panel (version propia, empezar en 1.0.0)
  indi_astrok_panel.xml.in     # grupo "Auxiliary" / "Dust Caps / Light Boxes", fabricante AstroK
  astrok_panel.cpp/.h          # driver: LightBox (ON/OFF + intensidad 0-255)
  astrok_canal.cpp/.h          # CanalSerie con DTR/RTS (copiar de AstroKRotadorEnfocador; sin BLE)
  astrok_protocolo.cpp/.h      # >P >S >L >D >B >J >V
```

- Abrir el USB **a mano** (no con el conector serie de INDI: resetea el C3), con DTR/RTS y la espera tras el reset.
- Busqueda de puerto: Espressif USB + `>P`, y guardar la ruta `/dev/serial/by-id/...` (no cambia entre reinicios); si falla el puerto guardado, buscar otra vez.
- El `.deb` se genera en la Raspberry con PINS por SSH (`scripts/build_indi.ps1` del rotador, adaptar o parametrizar). Debian 13, INDI 2.2.3, arm64.
- Pruebas: `indi_getprop`/`indi_setprop` y KStars/Ekos (Flat Calibration).
- El usuario de `indiserver` debe estar en `dialout`.

## Firmware: cambios previstos para los drivers

El protocolo sigue siendo el estandar Alnitak (los drivers valen tambien con un Flat-Man/Flip-Flat real). Cambios:

1. `Serial.flush()` tras cada respuesta si hace falta (ver arriba).
2. **Tapa con servo**: lectura del jumper de tapa al arrancar (id 19 / 99), servo por LEDC a 50 Hz en un canal >= 2 (en el C3 los canales 0 y 1 comparten timer, y el canal 0 ya lleva los 15,6 kHz de la tira), `>O`/`>C`/`>H` (parada), estado de `>S` ampliado, luz apagada con la tapa abierta o en movimiento y sin reencenderse al cerrar, servo enganchado solo al moverse (se suelta al llegar, para que no vibre ni consuma), OLED con el estado de la tapa y el encoder/pulsador para abrir/cerrar a mano.
3. Subir `custom_version` (0.1.0 -> 0.2.0) cuando el firmware este probado en placa.
4. Pendientes de hardware que **no** dependen de los drivers pero los condicionan: consumo del panel y del servo con alimentacion USB. (El XY-MOS ya se ha probado: conmuta con los 3,3 V del C3.)

Una extension tipo `:CG#`/`:UB#` (config y actualizacion por USB) queda fuera: el panel no tiene configuracion que guardar ni WiFi.

## Fases

| Fase | Contenido | Sale con |
|---|---|---|
| 0 | Probar el firmware en placa: PWM con XY-MOS a 3,3 V, brillo/parpadeo, consumo de la tira **con alimentacion USB**, protocolo con DTR/RTS (terminal o script) | Firmware validado (prerrequisito de todo) |
| 1 | Hardware de la tapa: soldar bloques de conexion donde iba el TMC, jumper de tapa, servo, alimentacion y condensador; pines segun `docs/cableado.png` | Servo moviendose desde un sketch de prueba |
| 2 | Firmware de la tapa (`>O`, `>C`, `>S` ampliado, luz apagada al mover, angulos y tiempos calibrados, OLED/encoder) + `tools/probar_protocolo.py` + `flush` | Protocolo (con y sin tapa) verificado desde PC |
| 3 | Driver ASCOM minimo: `DeviceLink` con DTR/RTS + `CoverCalibrator.cs` + perfil de puerto + dialogo simple. Compilar, registrar a mano con RegAsm | Conform sin errores; N.I.N.A. enciende y regula el panel |
| 4 | App independiente, auto-deteccion de puerto (`>P`), i18n es/en, instalador Inno, `build.ps1`, README de usuario | `AstroKPanel-Setup-<v>.exe` en `bin\` |
| 5 | Driver INDI (`LightBoxInterface` + `DustCapInterface`), CMake, `.deb` arm64 en la Raspberry | Ekos calibra flats con el panel |
| 6 | Cierre y publicacion: READMEs es/en del repo, versiones, licencias, subida a astrok.eu (seccion de flats que ya existe; `fw.php` si hay que listar el instalador) | Release 1.0 |
| 7 (opcional) | Mejoras: limite de brillo por firmware si el consumo lo pide, persistir brillo y estado de la tapa, BLE/Alpaca | A decidir |

Orden: la fase 0 va primero (y puede hacerse sin servo; el hardware de la tapa se anade despues) porque no tiene sentido pulir drivers para un hardware que quiza haya que cambiar (p. ej. tira de 12 V, otro conmutador). Las fases 2-3 (Windows) son las que dan valor; la 4 (INDI) es independiente y puede esperar.

## Preguntas abiertas

- Donde viven los drivers: **en este repo** (`ascom-driver/`, `indi-driver/`, recomendado, mismo esquema que el rotador) o en uno aparte.
- Publicacion: decidido, va en la seccion de flats de astrok.eu que ya existe (falta ver si `fw.php` debe listar el instalador).
- Jumper de tapa: decidido, GPIO4 con `INPUT_PULLUP` como el selector del rotador (LOW = con tapa).
- Como distingue el driver nuestro firmware de un Flip-Flat real para enviar `>H` (el estandar no lo tiene).
- Alimentacion: un solo cable USB; el 5 V de potencia sale de los pines 3 y 2 de `REG` (probado con el panel EL). Falta medir el consumo con el servo.
- ProgID definitivo (`ASCOM.AstroK.CoverCalibrator` propuesto).
