#ifndef ALNITAK_H
#define ALNITAK_H

#include <Arduino.h>
#include "Cover.h"
#include "FirmwareUpdate.h"

// Panel de flats con el protocolo Alnitak/Flat-Man por USB serie: id 19, o 99
// (Flip-Flat) si lleva tapa.
class Alnitak {
public:
    Alnitak(uint8_t pin, Cover& cover, FirmwareUpdate& updater);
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
    FirmwareUpdate& _updater;
    uint8_t _brightness;
    bool _isOn;

    // Cabe un trozo de la actualizacion de firmware (>WD, unos 1,4 KB).
    char _line[1600];
    uint16_t _len;

    void processCommand(char cmd, const char* data);
    void reply(char cmd, int val);
    void sendStatus();
    void sendCalibration();
    void sendIdentity();
    bool isLightAllowed();
    void updatePWM();
};

#endif
