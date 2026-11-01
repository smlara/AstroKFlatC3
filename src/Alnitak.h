#ifndef ALNITAK_H
#define ALNITAK_H

#include <Arduino.h>

// Panel de flats con el protocolo Alnitak/Flat-Man (id 19) por USB serie.
class Alnitak {
public:
    explicit Alnitak(uint8_t pin);
    void begin();
    void process();

    int getBrightness();
    void setBrightness(int val);
    bool isOn();
    void turnOn();
    void turnOff();

private:
    uint8_t _pin;
    uint8_t _brightness;
    bool _isOn;

    char _line[20];
    uint8_t _len;

    void processCommand(char cmd, const char* data);
    void sendStatus();
    void updatePWM();
};

#endif
