#include "Alnitak.h"
#include "Config.h"

Alnitak::Alnitak(uint8_t pin, Cover& cover, FirmwareUpdate& updater)
    : _pin(pin), _cover(cover), _updater(updater), _brightness(0), _isOn(false), _len(0)
{
    memset(_line, 0, sizeof(_line));
}

void Alnitak::begin() {
    // LEDC del C3: PWM_FREQ_HZ, 10 bits. El brillo (0-255) se escala a 0-1023.
    // Core Arduino 2.x: el canal se elige a mano.
    ledcSetup(PWM_CHANNEL, PWM_FREQ_HZ, PWM_BITS);
    ledcAttachPin(_pin, PWM_CHANNEL);
    updatePWM();
}

void Alnitak::process()
{
    // Sin bloqueo: acumula hasta fin de linea y entonces interpreta ">Cdatos".
    // Alnitak termina las ordenes con CR; los drivers AstroK, con LF. Valen
    // los dos (y CRLF): la linea vacia que deja el LF tras un CR se descarta.
    while (Serial.available() > 0)
    {
        char c = Serial.read();
        if (c == '\r' || c == '\n') {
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

    // Sin tapa, sus comandos no existen: no se contestan.
    if (!_cover.isPresent() && strchr("OCHUQ", cmd)) return;

    switch (cmd)
    {
    case 'P':
        reply('P', 0);
        break;

    case 'S':
        sendStatus();
        break;

    case 'J':
        reply('J', _brightness);
        break;

    case 'L':
        turnOn();
        reply('L', 0);
        break;

    case 'D':
        turnOff();
        reply('D', 0);
        break;

    case 'B':
        if (val >= 0 && val <= 255) {
            _brightness = val;
        }
        updatePWM();
        reply('B', _brightness);
        break;

    case 'V':
        reply('V', 1);
        break;

    case 'O':
        // La luz se apaga siempre, y antes de mover el servo.
        turnOff();
        _cover.open();
        reply('O', 0);
        break;

    case 'C':
        // Si ya esta cerrada no se toca la luz.
        if (_cover.getState() != COVER_CLOSED) turnOff();
        _cover.close();
        reply('C', 0);
        break;

    // Extensiones propias, fuera del protocolo Alnitak
    case 'H':   // parada de emergencia
        _cover.halt();
        turnOff();
        reply('H', 0);
        break;

    case 'U':   // calibracion: mover a un pulso en us
        if (val >= SERVO_MIN_US && val <= SERVO_MAX_US) {
            turnOff();
            _cover.jog(val);
        }
        sendCalibration();
        break;

    case 'I':   // identidad: version, variante y chip, para la actualizacion
        sendIdentity();
        break;

    case 'W':   // actualizacion de firmware (ver FirmwareUpdate.h)
        _updater.process(data, _cover.isMoving());
        break;

    case 'Q':   // calibracion: >Q lee, >Q1 guarda cerrada, >Q2 guarda abierta
        if (val == 1) {
            _cover.saveClosed();
        } else if (val == 2) {
            turnOff();
            _cover.saveOpen();
        }
        sendCalibration();
        break;

    default:
        break;
    }
}

void Alnitak::reply(char cmd, int val)
{
    char temp[16];
    snprintf(temp, sizeof(temp), "*%c%d%03d\n", cmd, _cover.isPresent() ? 99 : 19, val);
    Serial.print(temp);
    // El USB nativo del C3 puede retener una respuesta corta hasta la siguiente.
    Serial.flush();
}

void Alnitak::sendStatus()
{
    // *SidMLC: M motor (0/1), L luz (0/1), C tapa (ver CoverState; 0 sin tapa)
    reply('S', (_cover.isMoving() ? 100 : 0) + (_isOn ? 10 : 0) + (int)_cover.getState());
}

void Alnitak::sendCalibration()
{
    // *Q99pulso,cerrada,abierta en us (0 = sin definir)
    char temp[32];
    snprintf(temp, sizeof(temp), "*Q99%d,%d,%d\n", _cover.getPulse(), _cover.getClosedPulse(),
             _cover.getOpenPulse());
    Serial.print(temp);
    Serial.flush();
}

void Alnitak::sendIdentity()
{
    // *Iid<version>;<variante>;<chip>, p. ej. *I991.0.0;EL;5 (5 = ESP32-C3)
    char temp[48];
    snprintf(temp, sizeof(temp), "*I%d%s;%s;%d\n", _cover.isPresent() ? 99 : 19, FW_VERSION, FW_VARIANT,
             CONFIG_IDF_FIRMWARE_CHIP_ID);
    Serial.print(temp);
    Serial.flush();
}

bool Alnitak::isLightAllowed() {
    // Con tapa, la luz solo se enciende con ella cerrada y quieta.
    return !_cover.isPresent() || (!_cover.isMoving() && _cover.getState() == COVER_CLOSED);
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
    if (!_isOn && isLightAllowed()) {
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
