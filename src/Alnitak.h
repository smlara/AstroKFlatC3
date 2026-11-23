#ifndef ALNITAK_H
#define ALNITAK_H

#include <Arduino.h>
#include "Cover.h"

// Panel de flats con el protocolo Alnitak/Flat-Man por USB serie: id 19, o 99
// (Flip-Flat) si lleva tapa.
class Alnitak {
public:
    Alnitak(uint8_t pin, Cover& cover);
    void begin();
    void process();

    int getBrightness();
    void setBrightness(int val);
    bool isOn();
    void turnOn();
    void turnOff();

private:
    uint8_t _pin;
    Cover& _cover;
    uint8_t _brightness;
    bool _isOn;

    char _line[20];
    uint8_t _len;

    void processCommand(char cmd, const char* data);
    void reply(char cmd, int val);
    void sendStatus();
    void sendCalibration();
    bool isLightAllowed();
    void updatePWM();
};

#endif
