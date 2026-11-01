#include "Alnitak.h"
#include "Config.h"

Alnitak::Alnitak(uint8_t pin) : _pin(pin), _brightness(0), _isOn(false), _len(0)
{
    memset(_line, 0, sizeof(_line));
}

void Alnitak::begin() {
    // LEDC del C3: 15,625 kHz, 10 bits. El brillo (0-255) se escala a 0-1023.
    // Core Arduino 2.x: el canal se elige a mano.
    ledcSetup(PWM_CHANNEL, PWM_FREQ_HZ, PWM_BITS);
    ledcAttachPin(_pin, PWM_CHANNEL);
    updatePWM();
}

void Alnitak::process()
{
    // Sin bloqueo: acumula hasta '\n' y entonces interpreta ">Cdatos".
    while (Serial.available() > 0)
    {
        char c = Serial.read();
        if (c == '\r') continue;
        if (c == '\n') {
            _line[_len] = '\0';
            if (_len >= 2 && _line[0] == '>') {
                processCommand(_line[1], _line + 2);
            }
            _len = 0;
        } else if (_len < sizeof(_line) - 1) {
            _line[_len++] = c;
        } else {
            _len = 0; // linea demasiado larga: descartar
        }
    }
}

void Alnitak::processCommand(char cmd, const char* data)
{
    int val = atoi(data);
    char temp[16];

    switch (cmd)
    {
    case 'P':
        Serial.print("*P19000\n");
        break;

    case 'S':
        sendStatus();
        break;

    case 'J':
        snprintf(temp, sizeof(temp), "*J19%03d\n", _brightness);
        Serial.print(temp);
        break;

    case 'L':
        _isOn = true;
        updatePWM();
        Serial.print("*L19000\n");
        break;

    case 'D':
        _isOn = false;
        updatePWM();
        Serial.print("*D19000\n");
        break;

    case 'B':
        if (val >= 0 && val <= 255) {
            _brightness = val;
        }
        updatePWM();
        snprintf(temp, sizeof(temp), "*B19%03d\n", _brightness);
        Serial.print(temp);
        break;

    case 'V':
        Serial.print("*V19001\n");
        break;

    default:
        break;
    }
}

void Alnitak::sendStatus()
{
    // *SidMLC: id 19, M motor (0), L luz (0/1), C tapa (0)
    char statusStr[16];
    snprintf(statusStr, sizeof(statusStr), "*S190%d0\n", _isOn ? 1 : 0);
    Serial.print(statusStr);
}

void Alnitak::updatePWM() {
    ledcWrite(PWM_CHANNEL,_isOn ? ((uint32_t)_brightness << 2) : 0);
}

int Alnitak::getBrightness() {
    return _brightness;
}

void Alnitak::setBrightness(int val) {
    if (val < 0) val = 0;
    if (val > 255) val = 255;

    if (_brightness != val) {
        _brightness = val;
        if (_isOn) {
            updatePWM();
        }
    }
}

bool Alnitak::isOn() {
    return _isOn;
}

void Alnitak::turnOn() {
    if (!_isOn) {
        _isOn = true;
        updatePWM();
    }
}

void Alnitak::turnOff() {
    if (_isOn) {
        _isOn = false;
        updatePWM();
    }
}
