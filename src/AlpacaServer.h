#ifndef ALPACASERVER_H
#define ALPACASERVER_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiUdp.h>
#include <ArduinoJson.h>
#include "Alnitak.h"
#include "Cover.h"
#include "ExternalDisplay.h"

/*
 * Red del panel: WiFi, ASCOM Alpaca y la pagina de configuracion.
 *
 * WiFi: prueba las redes guardadas en orden ("networks" de Settings.h),
 * "retries" vueltas de "timeout_ms" cada intento. Si ninguna conecta, o no
 * hay ninguna, levanta su propio AP (ap_name / ap_password, 192.168.4.1).
 * Pulsar el encoder al arrancar fuerza el AP. Con wifi.enabled = false no se
 * toca la radio.
 *
 * Descubrimiento Alpaca: UDP 32227, "alpacadiscovery1" -> {"AlpacaPort":11111}
 *
 * Gestion (puerto 11111):
 *   GET /management/apiversions, /management/v1/description,
 *       /management/v1/configureddevices
 *
 * CoverCalibrator 0 (ICoverCalibratorV2), /api/v1/covercalibrator/0/...:
 *   comunes: connected (GET/PUT), connect, disconnect, connecting,
 *            description, driverinfo, driverversion, interfaceversion (2),
 *            name, supportedactions, devicestate; action y command* -> 0x400
 *   GET  brightness, maxbrightness (255), calibratorstate, coverstate,
 *        calibratorchanging (siempre false), covermoving
 *   PUT  calibratoron (Brightness), calibratoroff, opencover, closecover,
 *        haltcover. Sin tapa, las de la tapa dan NotImplemented (0x400) y
 *        coverstate es NotPresent. CalibratorOn con la tapa sin cerrar da
 *        InvalidOperation (0x40B): el panel no enciende.
 *
 * Pagina de configuracion (LittleFS, data/):
 *   GET  /, /setup, /setup/v1/covercalibrator/0/setup  -> setup.html
 *   GET  /api/setup/config      configuracion (sin redes no es secreto: va
 *                               en la misma red y sin contrasena, como en el
 *                               enfocador/rotador)
 *   POST /api/setup/config      mezcla las secciones recibidas y guarda
 *   POST /api/setup/factoryreset
 *   POST /api/setup/reboot
 *   GET  /api/setup/wifiscan    202 mientras escanea, luego la lista
 *   GET  /api/setup/state       estado del panel, la tapa y la red
 *   POST /api/setup/servo       calibracion: action=jog&us=N | saveclosed | saveopen
 * El puerto 80 redirige al 11111.
 */
class AlpacaServer {
public:
    AlpacaServer(Alnitak& panel, Cover& cover, ExternalDisplay& display);

    void begin(bool forceAP = false);
    void loop();

    // false si la configuracion tiene el WiFi apagado y no se forzo el AP.
    bool wifiActive() const { return _wifiActive; }
    // "STA 192.168.1.50", "AP 192.168.4.1" u "OFF".
    String networkText();

    // Se llama durante las esperas del arranque (conectar a cada red, subir
    // el AP): abrir el USB reinicia el C3, y la app pregunta enseguida.
    void setTickCallback(void (*cb)());

private:
    Alnitak& _panel;
    Cover& _cover;
    ExternalDisplay& _display;

    bool _wifiActive = false;
    bool _connected = false;
    uint32_t _serverTransaction = 0;
    void (*_tick)() = nullptr;

    WebServer* _server = nullptr;
    WebServer* _server80 = nullptr;
    WiFiUDP _udp;

    void tickDelay(unsigned long ms);
    void startWifi(bool forceAP);

    void setupRoutes();
    void on(const char* name, HTTPMethod method, std::function<void()> fn);

    // Alpaca
    String argCI(const char* name);
    uint32_t clientId();
    uint32_t clientTransaction();
    void send(JsonDocument& doc, int error = 0, const char* message = "");
    void sendValue(bool v);
    void sendValue(int v);
    void sendValue(const char* v);
    void sendError(int error, const char* message);
    bool putBool(const char* name, bool& out);

    int coverStatus();
    int calibratorStatus();

    void handleCalibratorOn();
    void handleCoverAction(void (AlpacaServer::*fn)());
    void doOpen();
    void doClose();
    void doHalt();
    void handleDeviceState();

    // Web
    bool serveFile(String path);
    void handleGetConfig();
    void handleSetConfig();
    void handleWifiScan();
    void handleState();
    void handleServo();
};

#endif
