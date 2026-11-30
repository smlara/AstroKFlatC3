AstroK Panel - ASCOM driver and control application
===================================================

WHAT WAS INSTALLED
------------------
1. The "AstroK Panel" ASCOM driver, for N.I.N.A. and other ASCOM-compatible
   programs (CoverCalibrator device).
2. The "AstroK Panel" application (Start menu and, if chosen, desktop), to
   control and calibrate the panel without any other program.

USING IT IN N.I.N.A.
--------------------
Equipment -> Flat Panel -> "AstroK Panel".
Click the gear, choose the COM port or the panel over Bluetooth (or click
Search), OK, and connect.

Over WiFi this driver is not needed: in N.I.N.A., pick the panel from the
Alpaca devices (it is found automatically on the same network).

Only one program can use the panel at a time: if the application is
connected, disconnect or close it before connecting from N.I.N.A.

LIGHT AND COVER
---------------
- In the window, brightness goes from 0 to 100 % and changes at once if the
  light is on. Turning on at 0 sets it to 100 %. In ASCOM programs it goes
  from 0 to 255.
- With a cover, the light only turns on with the cover closed and stopped.
  Opening turns it off; after closing it stays off until you turn it on.
- STOP halts the cover. Its position is then unknown until you fully open
  or close it.

CALIBRATING THE COVER
---------------------
It has to be done once; it is stored in the device itself.
1. Connect from the application. The first time, click "Go to centre" with
   the cover free to move: the servo will jump there.
2. Approach the closed point in small steps with the buttons and click
   "Save as closed". Do not force the servo against the end stop.
3. Do the same at the open point, with "Save as open".

The board does not sense the real cover position: it remembers the last one
it was sent to. If you move it by hand or a cable comes loose, it cannot tell.

WIFI AND BLUETOOTH (firmware 2.0)
---------------------------------
In the application, "WiFi and Bluetooth" tab:
- Known WiFi networks: the panel tries them in the order of the list. If
  none answers, it creates its own network (access point) and its web page
  is at http://192.168.4.1. Changes apply after a reboot, and the
  application connects again by itself.
- "Open the web page" opens the panel's page in the browser: light, cover,
  calibration and network.
- Bluetooth: the first time you connect over Bluetooth the application asks
  for a 4-digit PIN, which becomes the panel's PIN. Over USB it can be seen,
  changed or deleted with "Bluetooth PIN...". The ASCOM driver uses the PIN
  stored by the application: connect once from it before using the driver.
- Over USB the panel always answers, with or without a network: if you
  cannot reach it over WiFi, connect it by USB and check the settings here.
  "Factory reset" erases networks and PIN; the cover calibration is kept.

UPDATING THE FIRMWARE
---------------------
In the application, Firmware tab: "Check for updates" asks astrok.eu and
tells you when there is a newer version for your panel. You can
also flash an astrokpanel_*.bin file with its original name. If something
fails half-way, the panel keeps its previous firmware. The cover does not
move and its calibration is kept.

A panel with firmware older than 1.0.0 has to be flashed once over USB with
PlatformIO; after that it updates from here. Since 2.0 the web page is
flashed too, after the firmware and once the panel has restarted. Updating
over Bluetooth works, but it is much slower than over USB.

REQUIREMENTS
------------
- Windows with .NET Framework 4.8.1.
- ASCOM Platform 6 or later (https://ascom-standards.org) for the driver.
  The application does not need it.
- For Bluetooth, Windows 10 or 11 with Bluetooth 4.0 or later.
- The panel connected over USB. Opening the port may restart the device,
  which then takes a few seconds to answer; this is normal. Search may also
  restart other ESP32-C3 devices that are not in use.

UNINSTALLING
------------
From "Add or remove programs" in Windows. It also removes the driver's ASCOM
registration. The calibration stays in the device.
