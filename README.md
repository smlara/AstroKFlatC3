# AstroKFlatC3

Panel de flats con la placa AstroK (ESP32-C3 SuperMini) sin montar el TMC2209. Port de
AstroKFlatPanel (Arduino Nano) al C3, con el mismo protocolo Alnitak/Flat-Man por USB serie.

Estado: prueba de concepto. La tira es de **5 V** y sale del buck de la placa (12 V de entrada).

## Pines (placa AstroK)

| GPIO | Señal | Nota |
|------|-------|------|
| 5 | PWM al módulo XY-MOS | antes STEP; 15,6 kHz, 10 bits |
| 8 / 9 | SDA / SCL | OLED 128x64 |
| 1 / 3 / 0 | Encoder CLK / DT / SW | |

## Manejo

- Giro del encoder: brillo en pasos de 1 % o 10 %.
- Pulsación corta: cambia el paso (x1 / x10). Pulsación larga: enciende o apaga.

## Pendiente

- Medir el consumo de la tira frente al buck y a la pista de 5 V (0,254 mm, ~1 A).
- Comprobar que el XY-MOS conmuta bien con la señal de 3,3 V del C3 (con el Nano recibía 5 V).
- Driver ASCOM `CoverCalibrator` / INDI.

## Compilar

```
pio run
pio run -t upload
```

Licencia: GPL v3 (software), CERN OHL v2-S (hardware). Uso comercial no permitido sin permiso escrito.
