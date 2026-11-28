# AstroK Panel INDI driver

INDI driver for the AstroK advanced flat panel, for Linux clients such as
KStars/Ekos or PINS. It talks to the panel over **USB** with the same protocol
as the Windows ASCOM driver.

- **Light box**: on/off and brightness from 0 to 255 (`FLAT_LIGHT_CONTROL`,
  `FLAT_LIGHT_INTENSITY`), like any INDI flat panel.
- **Dust cap**: park (close), unpark (open) and abort (`CAP_PARK`,
  `CAP_ABORT`). Only shown when the panel has the cover jumper fitted.
- **Cover calibration** tab: move the servo to a pulse in µs and save it as the
  closed or open position, stored in the panel itself.

The light only turns on with the cover closed and stopped, and opening the
cover turns it off: the panel enforces it, and the driver reports it.

Generic Alnitak/Flip-Flat drivers do not work with this panel: INDI's standard
serial connection resets the ESP32-C3. This driver opens the port itself.

## Install the package

Download `indi-astrok-panel_<version>_arm64.deb` from https://astrok.eu/flat/
(built for 64-bit Raspberry Pi OS / Debian 13, as used by PINS) and install it:

```bash
sudo apt install ./indi-astrok-panel_<version>_arm64.deb
```

Then restart the INDI client (or PINS) so it reloads the driver list. The
driver is listed under Auxiliary, manufacturer AstroK, as **AstroK Panel**.

## Build from source

Requirements: INDI **2.0 or later** (`libindi-dev`; some distributions still
ship 1.9.x, which this driver does not build against), CMake 3.18+ and a C++17
compiler.

```bash
cd indi-driver
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j4
sudo cmake --install build
```

To build the `.deb` instead: `cmake --build build && cd build && cpack -G DEB`
(needs `dpkg-dev`). Releases are built on the target machine with
`scripts/build_indi.ps1 -Equipo user@host`, which leaves the package in `bin/`.

## Connecting

Connection tab: **USB port**, `/dev/ttyACM0` by default. *Find on USB* looks
for an Espressif USB port with an AstroK Panel and fills in a
`/dev/serial/by-id/...` path that does not change between reboots. If the
saved port fails on connect, the driver searches on its own. Searching opens
other free Espressif ports, which may restart those devices.

The user running `indiserver` must be in the `dialout` group to open
`/dev/ttyACM*`.

## Firmware

The driver works with any firmware of the panel; the firmware version is shown
in the General Info tab. Firmware updates are done from the Windows
application.
