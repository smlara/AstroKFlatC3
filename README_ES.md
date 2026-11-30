# AstroK Panel (AstroKFlatC3)

[English](README.md)

Panel de flats AstroK **avanzado** (el básico, con Arduino Nano y tira de LED, es
[AstroKFlatPanel](https://github.com/smlara/AstroKFlatPanel)), con la placa AstroK (ESP32-C3 SuperMini) sin montar el TMC2209, con **tapa
opcional movida por un servo** (flip cover). Habla el protocolo **Alnitak** por USB y Bluetooth,
**ASCOM Alpaca** por WiFi, y trae su propio driver ASCOM y una aplicación de control y
calibración, que también configura la red y actualiza el firmware.

## Qué hace

- **Panel electroluminiscente** con su inversor USB de 5 V, regulable de 0 a 100 % con PWM a
  1 kHz a través de un módulo XY-MOS.
- **Tapa con servo de 270°** (opcional, la activa el jumper `MODE1`): abrir, cerrar y parada de
  emergencia. La luz solo se enciende con la tapa cerrada y parada; al abrir se apaga sola.
- **Recuerda la posición de la tapa** al apagarse o reiniciarse, y no mueve el servo al arrancar.
- **Un solo cable USB**: alimentación y datos.
- **Bluetooth LE** (desde 2.0): el mismo protocolo que por USB, protegido con un PIN de 4 cifras.
- **WiFi** (desde 2.0): varias redes conocidas que se prueban por orden y, si no contesta
  ninguna, su propio punto de acceso (`AstroKPanel_XXXXXX`, 192.168.4.1). Sirve **ASCOM Alpaca**
  (CoverCalibrator, con descubrimiento) y una **página web** para manejar el panel, calibrar el
  servo y configurar la red.

## Software para Windows

El instalador `AstroKPanel-Setup-<versión>.exe` deja:

1. El **driver ASCOM "AstroK Panel"** (CoverCalibrator) para N.I.N.A., SGP y otros programas.
2. La aplicación **AstroK Panel**, que maneja luz y tapa, calibra el servo, configura el
   **WiFi y el Bluetooth** y **actualiza el firmware** (y su página web) desde internet
   (astrok.eu) o desde un fichero. Encuentra el panel por USB y por Bluetooth.

Por WiFi no hace falta driver: N.I.N.A. y otros clientes Alpaca encuentran el panel solos.

Los genéricos de Alnitak no valen con este panel: el USB nativo del ESP32-C3 solo contesta con
DTR y RTS activos, y en un orden concreto (ver `ascom-driver/DeviceLink.cs`).

## Software para Linux (INDI)

El paquete `indi-astrok-panel_<versión>_arm64.deb` instala el driver INDI **AstroK Panel** (caja de
luz y tapa) para PINS, KStars/Ekos y otros clientes INDI. Ver
[indi-driver/README.md](indi-driver/README.md).

## Pines

| GPIO | Señal | Nota |
|------|-------|------|
| 5 | PWM al XY-MOS | pad `STEP` del zócalo del TMC |
| 6 | Servo de la tapa | pad `DIR` |
| 4 | Jumper `MODE1` | a GND = con tapa |

> **Aviso:** el [esquema](docs/Esquema.pdf) incluye una pantalla y un encoder, pero no se usan en el
> proyecto final: el panel se maneja solo desde el ordenador (USB, Bluetooth o WiFi).

## Protocolo

Alnitak/Flat-Man (`>P`, `>S`, `>B`, `>J`, `>L`, `>D`, `>O`, `>C`, `>V`), id 19 sin tapa y 99 con
tapa. Extensiones propias: `>H` (parada de la tapa), `>U` y `>Q` (calibración del servo), `>I`
(versión, variante y chip), `>W` (actualización del firmware y de la web, ver
`src/FirmwareUpdate.h`) y, desde 2.0, `>N` (red y configuración) y `>A` (PIN de Bluetooth), ver
`src/Alnitak.h`. Las órdenes terminan en CR, LF o CRLF. La API Alpaca está descrita en
`src/AlpacaServer.h`.

## Compilar

```
pio run
pio run -e astrok-flat-c3-el -t upload
pio run -e astrok-flat-c3-el -t uploadfs   # página web (data\), solo la primera vez
.\scripts\build_fw.ps1           # firmwares para publicar, en bin\
.\ascom-driver\build.ps1         # instalador, en bin\
.\scripts\build_indi.ps1 -Equipo usuario@raspberry   # .deb de INDI, en bin\
```

Una placa con firmware anterior a 1.0.0 se graba una vez por USB con PlatformIO; desde la 1.0.0
las actualizaciones se hacen desde la aplicación. Desde la 2.0 el `.bin` publicado lleva el
firmware y la página web; para grabarlo hace falta la aplicación 2.0 o posterior. Cómo publicar: [PUBLICAR.md](PUBLICAR.md).

## Licencia

Este proyecto utiliza un modelo de **doble licencia**:

### Uso no comercial (open source)

- **Firmware y software** (todo el código fuente en `src/`, `data/`, `ascom-driver/` y `scripts/`): [GNU General Public License v3.0](LICENSE)
- **Hardware** (esquemas, diseños PCB y archivos mecánicos en `docs/`): [CERN Open Hardware Licence v2 - Strongly Reciprocal](LICENSE-HARDWARE)

Eres libre de usar, estudiar, modificar y compartir este proyecto para **uso personal, educativo o no comercial**, siempre que cualquier trabajo derivado permanezca abierto bajo las mismas licencias.

### Uso comercial

**Cualquier uso comercial — incluyendo, entre otros, la fabricación, venta o integración de este diseño en un producto o servicio — está estrictamente prohibido sin el permiso previo y por escrito del autor.**

Si estás interesado en una licencia comercial, abre una [consulta comercial](../../issues/new?labels=commercial-inquiry&title=Consulta+Licencia+Comercial) en este repositorio.

---

## Autor

**Sergio Martínez** — Entusiasta de la astrofotografía  
Preguntas, contribuciones y consultas comerciales: abre un [issue](../../issues) o inicia una [discusión](../../discussions).
