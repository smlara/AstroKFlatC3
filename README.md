# AstroK Panel (AstroKFlatC3)

[Español](README_ES.md)

The **advanced** AstroK flat panel (the basic one, with an Arduino Nano and an LED strip, is
[AstroKFlatPanel](https://github.com/smlara/AstroKFlatPanel)), built on the AstroK board (ESP32-C3 SuperMini) without the TMC2209, with an
**optional servo-driven flip cover**. It speaks the **Alnitak** protocol over USB and Bluetooth,
**ASCOM Alpaca** over WiFi, and comes with its own ASCOM driver and a control and calibration
application, which also configures the network and updates the firmware.

## What it does

- **Electroluminescent panel** with its 5 V USB inverter, dimmable from 0 to 100 % with PWM at
  1 kHz through an XY-MOS module.
- **270° servo cover** (optional, enabled by the `MODE1` jumper): open, close and emergency stop.
  The light only turns on with the cover closed and stopped; opening turns it off.
- **Remembers the cover position** across power cycles and restarts, and does not move the servo
  at start-up.
- **A single USB cable** for power and data.
- **Bluetooth LE** (since 2.0): the same protocol as over USB, protected by a 4-digit PIN.
- **WiFi** (since 2.0): several known networks tried in order and, if none answers, its own
  access point (`AstroKPanel_XXXXXX`, 192.168.4.1). It serves **ASCOM Alpaca**
  (CoverCalibrator, with discovery) and a **web page** to control the panel, calibrate the servo
  and set up the network.

## Windows software

The `AstroKPanel-Setup-<version>.exe` installer provides:

1. The **"AstroK Panel" ASCOM driver** (CoverCalibrator) for N.I.N.A., SGP and other programs.
2. The **AstroK Panel** application, which controls light and cover, calibrates the servo,
   configures **WiFi and Bluetooth** and **updates the firmware** (and its web page) from the
   internet (astrok.eu) or from a file. It finds the panel over USB and over Bluetooth.

Over WiFi no driver is needed: N.I.N.A. and other Alpaca clients find the panel by themselves.

Generic Alnitak drivers do not work with this panel: the ESP32-C3 native USB only answers with
DTR and RTS asserted, and in a specific order (see `ascom-driver/DeviceLink.cs`).

## Linux software (INDI)

The `indi-astrok-panel_<version>_arm64.deb` package installs the **AstroK Panel** INDI driver
(light box and dust cap) for PINS, KStars/Ekos and other INDI clients. See
[indi-driver/README.md](indi-driver/README.md).

## Pins

| GPIO | Signal | Note |
|------|--------|------|
| 5 | PWM to the XY-MOS | `STEP` pad of the TMC socket |
| 6 | Cover servo | `DIR` pad |
| 4 | `MODE1` jumper | to GND = with cover |

> **Note:** the [schematic](docs/Esquema.pdf) includes a display and an encoder, but they are not
> used in the final project: the panel is controlled only from the computer (USB, Bluetooth or
> WiFi).

## Protocol

Alnitak/Flat-Man (`>P`, `>S`, `>B`, `>J`, `>L`, `>D`, `>O`, `>C`, `>V`), id 19 without cover and
99 with cover. Own extensions: `>H` (cover stop), `>U` and `>Q` (servo calibration), `>I`
(version, variant and chip), `>W` (firmware and web update, see `src/FirmwareUpdate.h`) and,
since 2.0, `>N` (network and configuration) and `>A` (Bluetooth PIN), see `src/Alnitak.h`.
Commands end in CR, LF or CRLF. The Alpaca API is described in `src/AlpacaServer.h`.

## Building

```
pio run
pio run -e astrok-flat-c3-el -t upload
pio run -e astrok-flat-c3-el -t uploadfs   # web page (data\), first time only
.\scripts\build_fw.ps1           # firmwares to publish, in bin\
.\ascom-driver\build.ps1         # installer, in bin\
.\scripts\build_indi.ps1 -Equipo user@raspberry   # INDI .deb, in bin\
```

A board with firmware older than 1.0.0 has to be flashed once over USB with PlatformIO; from
1.0.0 on, updates are done from the application. Since 2.0 the published `.bin` carries the
firmware and the web page; application 2.0 or later is needed to flash it.

## License

This project uses a **dual licensing** model:

### Non-commercial use (open source)

- **Firmware and software** (all source code in `src/`, `data/`, `ascom-driver/` and `scripts/`): [GNU General Public License v3.0](LICENSE)
- **Hardware** (schematics, PCB designs, mechanical files in `docs/`): [CERN Open Hardware Licence v2 - Strongly Reciprocal](LICENSE-HARDWARE)

You are free to use, study, modify, and share this project for **personal, educational, or non-commercial purposes**, provided that any derivative work remains open under the same licenses.

### Commercial use

**Any commercial use — including but not limited to manufacturing, selling, or integrating this design into a product or service — is strictly prohibited without prior written permission from the author.**

If you are interested in a commercial license, please open a [commercial inquiry issue](../../issues/new?labels=commercial-inquiry&title=Commercial+License+Inquiry) in this repository.

---

## Author

**Sergio Martínez** — Astrophotography enthusiast  
Questions, contributions, and commercial inquiries: open an [issue](../../issues) or start a [discussion](../../discussions).
