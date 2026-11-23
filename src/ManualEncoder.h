#ifndef MANUAL_ENCODER_H
#define MANUAL_ENCODER_H

#include <Arduino.h>
#include "Config.h"

class ManualEncoder {
public:
    ManualEncoder(uint8_t clkPin = PIN_ENC_S1, uint8_t dtPin = PIN_ENC_S2, uint8_t swPin = PIN_ENC_SW);

    void begin();

    // Cambio del encoder ya multiplicado por el paso actual; 0 si no hay.
    int getDelta();

    // true una vez al detectar pulsacion larga (1 s): enciende/apaga.
    bool checkLongPress();

    // true una vez al detectar pulsacion corta: cambia el paso 1 <-> 10.
    bool checkShortPress();

    int getIncrement();

    // Parada de emergencia: estado del pulsador, y descartar la pulsacion en curso.
    bool isPressed();
    void cancelPress();

private:
    uint8_t _clk, _dt, _sw;

    bool _longPressRequested;
    bool _shortPressRequested;
    int _incrementStep;

    int _lastClkState;

    unsigned long _buttonPressStartTime;
    bool _isPressed;
    bool _actionTaken;
    unsigned long _lastButtonChangeTime;
};

#endif
