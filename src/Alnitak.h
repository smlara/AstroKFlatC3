#ifndef ALNITAK_H
#define ALNITAK_H

#include <Arduino.h>
#include "Cover.h"
#include "FirmwareUpdate.h"

/*
 * Panel de flats con el protocolo Alnitak/Flat-Man: id 19, o 99 (Flip-Flat)
 * si lleva tapa. Llega por USB y, con las mismas ordenes, por BLE (ver
 * BleLink.h); la respuesta sale por el canal que trajo la orden. Una orden
 * por linea, terminada en CR, LF o CRLF.
 *
 * Alnitak: >P >S >J >L >D >B<n> >V, y con tapa >O >C. Respuesta *<X><id><ddd>.
 *
 * Extensiones propias (fuera de Alnitak):
 *   >H          parada de emergencia de la tapa.
 *   >U<us>      calibracion: mover el servo a un pulso.        -> *Q99p,c,a
 *   >Q, >Q1, >Q2  leer calibracion, guardar cerrada / abierta. -> *Q99p,c,a
 *   >I          identidad: *I<id><version>;<variante>;<chip>
 *   >W...       actualizacion de firmware y web (FirmwareUpdate.h).
 *
 * Desde 2.0, red y configuracion (las usa la app; por HTTP no sirven cuando
 * lo que falla es justo la WiFi):
 *   >NG         configuracion (JSON de Settings.h) en base64: *N<b64>
 *   >NS<b64>    guarda la configuracion: *NOK o *NER. La red cambia al
 *               reiniciar (>NR).
 *   >NI         estado de red: *NSTA:<ip>, *NAP:<ip> o *NOFF:0.0.0.0
 *   >NR         reinicia: *NOK
 *   >NF         valores de fabrica (configuracion y PIN de BLE; la
 *               calibracion del servo se queda) y reinicia: *NOK
 * El JSON va en base64 porque SSID y contrasenas pueden llevar cualquier
 * caracter, incluidos los fines de linea.
 *
 *   >AQ         ¿tiene PIN de Bluetooth? *A1 o *A0
 *   >AA<pin>    da el PIN en una conexion BLE: *AOK, *AER:PIN o *AER:PARAMS.
 *               Sin PIN guardado, este se queda. Hasta darlo, por BLE todo lo
 *               demas contesta *AER:PIN; tras 3 fallos se corta. Por USB no
 *               se pide (*AOK siempre).
 *   >AP         solo USB: el PIN, o *A- si no hay. >AP<pin> lo cambia.
 *   >AR         solo USB: borra el PIN.
 * Por BLE, >AP y >AR contestan *AER.
 */
class Alnitak {
public:
    Alnitak(uint8_t pin, Cover& cover, FirmwareUpdate& updater);
    void begin();
    // Atiende USB y BLE.
    void process();

    int getBrightness();
    void setBrightness(int val);
    bool isOn();
    void turnOn();
    void turnOff();
    // Con tapa, la luz solo se enciende con ella cerrada y quieta.
    bool isLightAllowed();

private:
    // Cabe un trozo de la actualizacion de firmware (>WD, unos 1,4 KB).
    struct Channel {
        Stream* stream;
        char line[1600];
        uint16_t len;
    };

    uint8_t _pin;
    Cover& _cover;
    FirmwareUpdate& _updater;
    uint8_t _brightness;
    bool _isOn;

    Channel _usb;
    Channel _ble;
    // Canal de la orden en curso: ahi va la respuesta.
    Stream* _out;

    void processChannel(Channel& ch);
    void processCommand(char cmd, const char* data);
    void handleNetwork(const char* data);
    void handlePin(const char* data, bool viaBle);
    void reply(char cmd, int val);
    void replyText(char cmd, const String& text);
    void sendStatus();
    void sendCalibration();
    void sendIdentity();
    void updatePWM();
};

#endif
