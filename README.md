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

## Alimentación y tira

- La placa AstroK entra a 12 V (jack, 20 V / 3 A máx.) y un módulo **buck de 12 V a 5 V (1 A)** alimenta el ESP32-C3 y el OLED. La tira de 5 V sale de ese mismo buck.
- Tira: **máximo 1 m a 120 LED/m**. Consumo estimado a brillo máximo ~600 mA (escalado de ~300 mA/m a 60 LED/m; sin medir, puede llegar a 0,8–1 A/m según el LED). Con ~80 mA de la placa son ~700 mA, dentro del 70–80 % que conviene pedir a un buck de 1 A.
- La tira va por **cable directo** desde el buck (o sus pads) al módulo XY-MOS, no por las pistas de 5 V de la placa (0,254 mm, ~1 A máx.).
- Conmutación: módulo **XY-MOS** (entrada por optoacoplador), por eso el PWM es de 15,6 kHz como en AstroKFlatPanel. Con el Nano recibía 5 V en la entrada; aquí recibe 3,3 V del C3: hay que comprobar que conmuta bien (rango de entrada de tu modelo, brillo máximo, parpadeo a poco brillo).
- Alternativa si el consumo medido pasa de ~700 mA: limitar el brillo máximo por firmware o usar tira de 12 V directa.
- No se limita el brillo máximo por firmware de momento (decisión: se mide primero).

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
