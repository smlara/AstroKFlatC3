# AstroK Panel (AstroKFlatC3)

[Español](README_ES.md)

The **advanced** AstroK flat panel (the basic one, with an Arduino Nano and an LED strip, is
[AstroKFlatPanel](https://github.com/smlara/AstroKFlatPanel)), built on the AstroK board (ESP32-C3 SuperMini) without the TMC2209, with an
**optional servo-driven flip cover**. It speaks the **Alnitak** protocol over USB and comes with
its own ASCOM driver and a control and calibration application, which also updates the firmware.

## What it does

- **Electroluminescent panel** with its 5 V USB inverter, dimmable from 0 to 100 % with PWM at
  1 kHz through an XY-MOS module.
- **270° servo cover** (optional, enabled by the `MODE1` jumper): open, close and emergency stop.
  The light only turns on with the cover closed and stopped; opening turns it off.
- **Remembers the cover position** across power cycles and restarts, and does not move the servo
  at start-up.
- **A single USB cable** for power and data.

## Windows software

The `AstroKPanel-Setup-<version>.exe` installer provides:

1. The **"AstroK Panel" ASCOM driver** (CoverCalibrator) for N.I.N.A., SGP and other programs.
2. The **AstroK Panel** application, which controls light and cover, calibrates the servo and
   **updates the firmware** from the internet (astrok.eu) or from a file.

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
> used in the final project: the panel is controlled only from the computer, over USB.

## Protocol

Alnitak/Flat-Man (`>P`, `>S`, `>B`, `>J`, `>L`, `>D`, `>O`, `>C`, `>V`), id 19 without cover and
99 with cover. Own extensions: `>H` (cover stop), `>U` and `>Q` (servo calibration), `>I`
(version, variant and chip) and `>W` (firmware update, see `src/FirmwareUpdate.h`).

## Building

```
pio run
pio run -e astrok-flat-c3-el -t upload
.\scripts\build_fw.ps1           # firmwares to publish, in bin\
.\ascom-driver\build.ps1         # installer, in bin\
.\scripts\build_indi.ps1 -Equipo user@raspberry   # INDI .deb, in bin\
```

A board with firmware older than 1.0.0 has to be flashed once over USB with PlatformIO; from
1.0.0 on, updates are done from the application.

## License

This project uses a **dual licensing** model:

### Non-commercial use (open source)

- **Firmware and software** (all source code in `src/`, `ascom-driver/` and `scripts/`): [GNU General Public License v3.0](LICENSE)
- **Hardware** (schematics, PCB designs, mechanical files in `docs/`): [CERN Open Hardware Licence v2 - Strongly Reciprocal](LICENSE-HARDWARE)

You are free to use, study, modify, and share this project for **personal, educational, or non-commercial purposes**, provided that any derivative work remains open under the same licenses.

### Commercial use

**Any commercial use — including but not limited to manufacturing, selling, or integrating this design into a product or service — is strictly prohibited without prior written permission from the author.**

If you are interested in a commercial license, please open a [commercial inquiry issue](../../issues/new?labels=commercial-inquiry&title=Commercial+License+Inquiry) in this repository.

---

## Author

**Sergio Martínez** — Astrophotography enthusiast  
Questions, contributions, and commercial inquiries: open an [issue](../../issues) or start a [discussion](../../discussions).
