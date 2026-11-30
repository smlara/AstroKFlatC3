#include "Alnitak.h"
#include "Config.h"
#include "BleLink.h"
#include "Settings.h"
#include <WiFi.h>
#include "mbedtls/base64.h"

static String b64Encode(const String& plain)
{
    size_t need = 0;
    mbedtls_base64_encode(nullptr, 0, &need, (const unsigned char*)plain.c_str(), plain.length());
    if (need == 0) return "";
    char* buf = (char*)malloc(need + 1);
    if (!buf) return "";
    size_t n = 0;
    String out;
    if (mbedtls_base64_encode((unsigned char*)buf, need, &n, (const unsigned char*)plain.c_str(), plain.length()) == 0) {
        buf[n] = '\0';
        out = buf;
    }
    free(buf);
    return out;
}

static bool b64Decode(const char* coded, String& out)
{
    size_t len = strlen(coded);
    size_t need = 0;
    mbedtls_base64_decode(nullptr, 0, &need, (const unsigned char*)coded, len);
    if (need == 0) return false;
    char* buf = (char*)malloc(need + 1);
    if (!buf) return false;
    size_t n = 0;
    int r = mbedtls_base64_decode((unsigned char*)buf, need, &n, (const unsigned char*)coded, len);
    if (r == 0) {
        buf[n] = '\0';
        out = buf;
    }
    free(buf);
    return r == 0;
}

Alnitak::Alnitak(uint8_t pin, Cover& cover, FirmwareUpdate& updater)
    : _pin(pin), _cover(cover), _updater(updater), _brightness(0), _isOn(false), _out(&Serial)
{
    _usb.stream = &Serial;
    _usb.len = 0;
    _ble.stream = &bleLink;
    _ble.len = 0;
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
    processChannel(_usb);
    if (bleLink.activo()) processChannel(_ble);
}

void Alnitak::processChannel(Channel& ch)
{
    // Sin bloqueo: acumula hasta fin de linea y entonces interpreta ">Cdatos".
    // Alnitak termina las ordenes con CR; los drivers AstroK, con LF. Valen
    // los dos (y CRLF): la linea vacia que deja el LF tras un CR se descarta.
    // Cada canal tiene su buffer: una orden a medias por USB no se mezcla con
    // una que llegue por BLE.
    while (ch.stream->available() > 0)
    {
        char c = ch.stream->read();
        if (c == '\r' || c == '\n') {
            ch.line[ch.len] = '\0';
            if (ch.len >= 2 && ch.line[0] == '>') {
                _out = ch.stream;
                processCommand(ch.line[1], ch.line + 2);
            }
            ch.len = 0;
        } else if (ch.len < sizeof(ch.line) - 1) {
            ch.line[ch.len++] = c;
        } else {
            ch.len = 0; // linea demasiado larga: descartar
        }
    }
}

void Alnitak::processCommand(char cmd, const char* data)
{
    int val = atoi(data);
    bool viaBle = (_out == &bleLink);

    // Por BLE, hasta dar el PIN solo se atiende lo necesario para darlo.
    if (viaBle && !bleLink.autenticado() && !(cmd == 'A' && (data[0] == 'Q' || data[0] == 'A'))) {
        replyText('A', "ER:PIN");
        return;
    }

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
        _updater.process(data, _cover.isMoving(), *_out);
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

    case 'N':   // red y configuracion
        handleNetwork(data);
        break;

    case 'A':   // PIN de Bluetooth
        handlePin(data, viaBle);
        break;

    default:
        break;
    }
}

void Alnitak::handleNetwork(const char* data)
{
    switch (data[0])
    {
    case 'G':
        replyText('N', b64Encode(Settings::json()));
        break;

    case 'S': {
        // Se valida antes de guardar: un JSON roto en NVS dejaria el equipo
        // sin configuracion utilizable en el siguiente arranque.
        String json;
        bool ok = data[1] && b64Decode(data + 1, json) && Settings::save(json);
        replyText('N', ok ? "OK" : "ER");
        break;
    }

    case 'I': {
        wifi_mode_t mode = WiFi.getMode();
        if ((mode == WIFI_STA) && WiFi.status() == WL_CONNECTED)
            replyText('N', "STA:" + WiFi.localIP().toString());
        else if (mode == WIFI_AP || mode == WIFI_AP_STA)
            replyText('N', "AP:" + WiFi.softAPIP().toString());
        else
            replyText('N', "OFF:0.0.0.0");
        break;
    }

    case 'F':
        // Existe por USB, y no solo en la web, porque cuando hace falta suele
        // ser justo cuando no hay forma de llegar al equipo por red.
        Settings::factoryReset();
        // fall through
    case 'R':
        // Los cambios de red solo se aplican al arrancar.
        replyText('N', "OK");
        delay(200);
        ESP.restart();
        break;

    default:
        replyText('N', "ER");
        break;
    }
}

void Alnitak::handlePin(const char* data, bool viaBle)
{
    String params = data[0] ? String(data + 1) : String();
    switch (data[0])
    {
    case 'Q':
        replyText('A', bleLink.pinDefinido() ? "1" : "0");
        return;

    case 'A':
        if (!viaBle || bleLink.autenticar(params)) replyText('A', "OK");
        else if (!BleLink::pinValido(params)) replyText('A', "ER:PARAMS");
        else replyText('A', "ER:PIN");
        return;
    }

    // Ver, cambiar o borrar el PIN solo por USB: quien tiene el cable tiene
    // el equipo en la mano.
    if (viaBle) { replyText('A', "ER"); return; }

    switch (data[0])
    {
    case 'P':
        if (params.length() == 0) replyText('A', bleLink.pinDefinido() ? bleLink.pin() : String("-"));
        else replyText('A', bleLink.fijarPin(params) ? "OK" : "ER:PARAMS");
        break;

    case 'R':
        bleLink.borrarPin();
        replyText('A', "OK");
        break;

    default:
        replyText('A', "ER");
        break;
    }
}

void Alnitak::reply(char cmd, int val)
{
    char temp[16];
    snprintf(temp, sizeof(temp), "*%c%d%03d\n", cmd, _cover.isPresent() ? 99 : 19, val);
    _out->print(temp);
    // El USB nativo del C3 puede retener una respuesta corta hasta la siguiente.
    _out->flush();
}

void Alnitak::replyText(char cmd, const String& text)
{
    _out->print('*');
    _out->print(cmd);
    _out->print(text);
    _out->print('\n');
    _out->flush();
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
    _out->print(temp);
    _out->flush();
}

void Alnitak::sendIdentity()
{
    // *Iid<version>;<variante>;<chip>, p. ej. *I992.0.0;EL;5 (5 = ESP32-C3)
    char temp[48];
    snprintf(temp, sizeof(temp), "*I%d%s;%s;%d\n", _cover.isPresent() ? 99 : 19, FW_VERSION, FW_VARIANT,
             CONFIG_IDF_FIRMWARE_CHIP_ID);
    _out->print(temp);
    _out->flush();
}

bool Alnitak::isLightAllowed() {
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
