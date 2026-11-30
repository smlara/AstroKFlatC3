#include "AlpacaServer.h"
#include "Config.h"
#include "Settings.h"
#include <LittleFS.h>

#define DEVICE_PATH "/api/v1/covercalibrator/0/"

// Codigos de error de Alpaca
#define ERR_NOT_IMPLEMENTED 0x400
#define ERR_INVALID_VALUE 0x401
#define ERR_INVALID_OPERATION 0x40B

// Estados de ASCOM (CoverStatus y CalibratorStatus)
enum { COVER_NOT_PRESENT = 0, COVER_ST_CLOSED = 1, COVER_ST_MOVING = 2, COVER_ST_OPEN = 3,
       COVER_ST_UNKNOWN = 4, COVER_ST_ERROR = 5 };
enum { CAL_OFF = 1, CAL_READY = 3 };

AlpacaServer::AlpacaServer(Alnitak& panel, Cover& cover, ExternalDisplay& display)
    : _panel(panel), _cover(cover), _display(display) {}

void AlpacaServer::setTickCallback(void (*cb)()) { _tick = cb; }

void AlpacaServer::tickDelay(unsigned long ms)
{
    unsigned long start = millis();
    do {
        if (_tick) _tick();
        delay(5);
    } while (millis() - start < ms);
}

// ---------------------------------------------------------------------------
// WiFi
// ---------------------------------------------------------------------------

void AlpacaServer::begin(bool forceAP)
{
    if (!Settings::wifiEnabled() && !forceAP) {
        _wifiActive = false;
        return;
    }
    _wifiActive = true;

    LittleFS.begin(true);
    startWifi(forceAP);

    _server = new WebServer(ALPACA_PORT);
    _server80 = new WebServer(80);
    // Por defecto handleClient() hace delay(1) sin clientes, y loop() tambien
    // lleva la rampa del servo: sin esto el bucle se queda en ~500 vueltas/s.
    _server->enableDelay(false);
    _server80->enableDelay(false);

    setupRoutes();
    _server->begin();

    _server80->onNotFound([this]() {
        String host = _server80->hostHeader();
        int colon = host.indexOf(':');
        if (colon >= 0) host = host.substring(0, colon);
        if (host == "") host = (WiFi.getMode() == WIFI_STA ? WiFi.localIP() : WiFi.softAPIP()).toString();
        _server80->sendHeader("Location", "http://" + host + ":" + String(ALPACA_PORT) + _server80->uri(), true);
        _server80->send(301, "text/plain", "");
    });
    _server80->begin();

    _udp.begin(ALPACA_DISCOVERY_PORT);
}

void AlpacaServer::startWifi(bool forceAP)
{
    JsonDocument doc;
    deserializeJson(doc, Settings::json());
    JsonObject wifi = doc["wifi"];

    String apName = wifi["ap_name"] | "";
    String apPass = wifi["ap_password"] | "";
    if (apName.length() == 0) apName = Settings::deviceName();

    // El nombre en el router; tiene que ir antes de arrancar la estacion.
    WiFi.setHostname(Settings::deviceName().c_str());
    WiFi.mode(WIFI_STA);
    // El SuperMini C3 no emite bien a potencia alta (antena junto al
    // cristal). Medido en placa: a 15 dBm o mas la estacion no conecta, a
    // 8,5 dBm unas veces si y otras no, a 7 y 5 dBm siempre; el AP se ve
    // seguro a 5 dBm. Claves tx_power y ap_tx_power (app y web), en cuartos
    // de dBm (28 = 7 dBm).
    wifi_power_t txPower = (wifi_power_t)(int)(wifi["tx_power"] | (int)WIFI_POWER_7dBm);
    wifi_power_t apTxPower = (wifi_power_t)(int)(wifi["ap_tx_power"] | (int)WIFI_POWER_5dBm);
    WiFi.setTxPower(txPower);

    bool connected = false;
    if (!forceAP) {
        int timeout = wifi["timeout_ms"] | DEFAULT_WIFI_TIMEOUT_MS;
        int retries = wifi["retries"] | DEFAULT_WIFI_RETRIES;
        JsonArray networks = wifi["networks"].as<JsonArray>();
        for (int r = 0; r < retries && !connected && networks.size() > 0; r++) {
            for (JsonVariant net : networks) {
                const char* ssid = net["ssid"];
                if (!ssid || !*ssid) continue;
                _display.showWelcome("WIFI", ssid);
                WiFi.begin(ssid, net["password"] | "");
                unsigned long start = millis();
                while (WiFi.status() != WL_CONNECTED && millis() - start < (unsigned long)timeout) tickDelay(100);
                if (WiFi.status() == WL_CONNECTED) { connected = true; break; }
                WiFi.disconnect();
            }
        }
    }

    if (!connected) {
        WiFi.disconnect();
        WiFi.mode(WIFI_AP_STA);
        tickDelay(100);
        _display.showWelcome("AP", apName);
        // IP fija antes de softAP(): sin ella, en AP_STA el beacon sale de
        // forma poco fiable en algunos cores.
        IPAddress ip(192, 168, 4, 1);
        WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
        // WPA2 pide 8 caracteres como minimo; con menos, AP abierto.
        if (apPass.length() >= 8) WiFi.softAP(apName.c_str(), apPass.c_str());
        else WiFi.softAP(apName.c_str());
        WiFi.setTxPower(apTxPower);
        tickDelay(100);
    }
}

String AlpacaServer::networkText()
{
    if (!_wifiActive) return "OFF";
    wifi_mode_t mode = WiFi.getMode();
    if (mode == WIFI_STA && WiFi.status() == WL_CONNECTED) return "STA " + WiFi.localIP().toString();
    if (mode == WIFI_AP || mode == WIFI_AP_STA) return "AP " + WiFi.softAPIP().toString();
    return "OFF";
}

void AlpacaServer::loop()
{
    if (!_wifiActive) return;

    int size = _udp.parsePacket();
    if (size) {
        char buf[64];
        int len = _udp.read(buf, sizeof(buf) - 1);
        buf[len > 0 ? len : 0] = '\0';
        if (strstr(buf, "alpacadiscovery1")) {
            _udp.beginPacket(_udp.remoteIP(), _udp.remotePort());
            _udp.print("{\"AlpacaPort\":" + String(ALPACA_PORT) + "}");
            _udp.endPacket();
        }
    }

    _server->handleClient();
    _server80->handleClient();
}

// ---------------------------------------------------------------------------
// Alpaca: utilidades
// ---------------------------------------------------------------------------

// En GET los nombres de los parametros no distinguen mayusculas; en PUT si.
String AlpacaServer::argCI(const char* name)
{
    for (int i = 0; i < _server->args(); i++)
        if (_server->argName(i).equalsIgnoreCase(name)) return _server->arg(i);
    return "";
}

static uint32_t toId(const String& s)
{
    long v = s.toInt();
    return v < 0 ? 0 : (uint32_t)v;
}

uint32_t AlpacaServer::clientId()
{
    return toId(_server->method() == HTTP_GET ? argCI("ClientID") : _server->arg("ClientID"));
}

uint32_t AlpacaServer::clientTransaction()
{
    return toId(_server->method() == HTTP_GET ? argCI("ClientTransactionID") : _server->arg("ClientTransactionID"));
}

void AlpacaServer::send(JsonDocument& doc, int error, const char* message)
{
    doc["ClientTransactionID"] = clientTransaction();
    doc["ServerTransactionID"] = ++_serverTransaction;
    doc["ErrorNumber"] = error;
    doc["ErrorMessage"] = message;
    String out;
    serializeJson(doc, out);
    _server->send(200, "application/json", out);
}

void AlpacaServer::sendValue(bool v) { JsonDocument d; d["Value"] = v; send(d); }
void AlpacaServer::sendValue(int v) { JsonDocument d; d["Value"] = v; send(d); }
void AlpacaServer::sendValue(const char* v) { JsonDocument d; d["Value"] = v; send(d); }
void AlpacaServer::sendError(int error, const char* message) { JsonDocument d; send(d, error, message); }

// Lee un booleano de un PUT. false (y ya contestado 400) si falta o no vale.
bool AlpacaServer::putBool(const char* name, bool& out)
{
    if (!_server->hasArg(name)) { _server->send(400, "text/plain", String("Missing ") + name); return false; }
    String v = _server->arg(name);
    if (v.equalsIgnoreCase("true")) out = true;
    else if (v.equalsIgnoreCase("false")) out = false;
    else { _server->send(400, "text/plain", String("Invalid ") + name); return false; }
    return true;
}

void AlpacaServer::on(const char* name, HTTPMethod method, std::function<void()> fn)
{
    _server->on(String(DEVICE_PATH) + name, method, fn);
}

int AlpacaServer::coverStatus()
{
    if (!_cover.isPresent()) return COVER_NOT_PRESENT;
    if (_cover.isMoving()) return COVER_ST_MOVING;
    switch (_cover.getState()) {
    case COVER_CLOSED: return COVER_ST_CLOSED;
    case COVER_OPEN: return COVER_ST_OPEN;
    case COVER_ERROR: return COVER_ST_ERROR;
    default: return COVER_ST_UNKNOWN;
    }
}

int AlpacaServer::calibratorStatus() { return _panel.isOn() ? CAL_READY : CAL_OFF; }

// ---------------------------------------------------------------------------
// Rutas
// ---------------------------------------------------------------------------

void AlpacaServer::setupRoutes()
{
    // --- Gestion ---
    _server->on("/management/apiversions", HTTP_GET, [this]() {
        JsonDocument d;
        d["Value"].to<JsonArray>().add(1);
        send(d);
    });
    _server->on("/management/v1/description", HTTP_GET, [this]() {
        JsonDocument d;
        JsonObject v = d["Value"].to<JsonObject>();
        v["ServerName"] = "AstroK Panel";
        v["Manufacturer"] = "Sergio Martínez Lara";
        v["ManufacturerVersion"] = FW_VERSION;
        v["Location"] = "Madrid, Spain";
        send(d);
    });
    _server->on("/management/v1/configureddevices", HTTP_GET, [this]() {
        JsonDocument d;
        JsonObject dev = d["Value"].to<JsonArray>().add<JsonObject>();
        dev["DeviceName"] = "AstroK Panel";
        dev["DeviceType"] = "CoverCalibrator";
        dev["DeviceNumber"] = 0;
        dev["UniqueID"] = "AstroK-Panel-" + Settings::deviceName().substring(strlen(DEVICE_NAME_PREFIX));
        send(d);
    });

    // --- Comunes ---
    on("connected", HTTP_GET, [this]() { sendValue(_connected); });
    on("connected", HTTP_PUT, [this]() {
        bool v;
        if (!putBool("Connected", v)) return;
        _connected = v;
        sendError(0, "");
    });
    // Interfaz V2 (Platform 7): conectar es inmediato.
    on("connect", HTTP_PUT, [this]() { _connected = true; sendError(0, ""); });
    on("disconnect", HTTP_PUT, [this]() { _connected = false; sendError(0, ""); });
    on("connecting", HTTP_GET, [this]() { sendValue(false); });
    on("description", HTTP_GET, [this]() { sendValue("AstroK flat panel (Alnitak compatible)"); });
    on("driverinfo", HTTP_GET, [this]() { sendValue("AstroK Panel firmware, ASCOM Alpaca CoverCalibrator"); });
    on("driverversion", HTTP_GET, [this]() { sendValue(FW_VERSION); });
    on("interfaceversion", HTTP_GET, [this]() { sendValue(2); });
    on("name", HTTP_GET, [this]() { sendValue("AstroK Panel"); });
    on("supportedactions", HTTP_GET, [this]() {
        JsonDocument d;
        d["Value"].to<JsonArray>();
        send(d);
    });
    for (const char* c : { "action", "commandblind", "commandbool", "commandstring" })
        on(c, HTTP_PUT, [this]() { sendError(ERR_NOT_IMPLEMENTED, "Not implemented"); });
    on("devicestate", HTTP_GET, [this]() { handleDeviceState(); });

    // --- CoverCalibrator ---
    on("brightness", HTTP_GET, [this]() { sendValue(_panel.isOn() ? _panel.getBrightness() : 0); });
    on("maxbrightness", HTTP_GET, [this]() { sendValue(255); });
    on("calibratorstate", HTTP_GET, [this]() { sendValue(calibratorStatus()); });
    on("coverstate", HTTP_GET, [this]() { sendValue(coverStatus()); });
    on("calibratorchanging", HTTP_GET, [this]() { sendValue(false); });
    on("covermoving", HTTP_GET, [this]() { sendValue(_cover.isPresent() && _cover.isMoving()); });
    on("calibratoron", HTTP_PUT, [this]() { handleCalibratorOn(); });
    on("calibratoroff", HTTP_PUT, [this]() { _panel.turnOff(); sendError(0, ""); });
    on("opencover", HTTP_PUT, [this]() { handleCoverAction(&AlpacaServer::doOpen); });
    on("closecover", HTTP_PUT, [this]() { handleCoverAction(&AlpacaServer::doClose); });
    on("haltcover", HTTP_PUT, [this]() { handleCoverAction(&AlpacaServer::doHalt); });

    // --- Pagina de configuracion ---
    auto page = [this]() { serveFile("/setup.html"); };
    _server->on("/", HTTP_GET, page);
    _server->on("/setup", HTTP_GET, page);
    _server->on("/setup/v1/covercalibrator/0/setup", HTTP_GET, page);
    _server->on("/api/v1/firmwareversion", HTTP_GET, [this]() { sendValue(FW_VERSION); });
    _server->on("/api/setup/config", HTTP_GET, [this]() { handleGetConfig(); });
    _server->on("/api/setup/config", HTTP_POST, [this]() { handleSetConfig(); });
    _server->on("/api/setup/factoryreset", HTTP_POST, [this]() {
        Settings::factoryReset();
        _server->send(200, "application/json", "{\"status\":\"ok\"}");
        delay(500);
        ESP.restart();
    });
    _server->on("/api/setup/reboot", HTTP_POST, [this]() {
        _server->send(200, "application/json", "{\"status\":\"ok\"}");
        delay(500);
        ESP.restart();
    });
    _server->on("/api/setup/wifiscan", HTTP_GET, [this]() { handleWifiScan(); });
    _server->on("/api/setup/state", HTTP_GET, [this]() { handleState(); });
    _server->on("/api/setup/servo", HTTP_POST, [this]() { handleServo(); });

    _server->onNotFound([this]() {
        if (!serveFile(_server->uri())) _server->send(404, "text/plain", "Not Found");
    });
}

void AlpacaServer::handleDeviceState()
{
    JsonDocument d;
    JsonArray v = d["Value"].to<JsonArray>();
    auto add = [&v](const char* name, int value) {
        JsonObject o = v.add<JsonObject>();
        o["Name"] = name;
        o["Value"] = value;
    };
    add("Brightness", _panel.isOn() ? _panel.getBrightness() : 0);
    add("CalibratorState", calibratorStatus());
    add("CoverState", coverStatus());
    JsonObject c = v.add<JsonObject>();
    c["Name"] = "CalibratorChanging";
    c["Value"] = false;
    JsonObject m = v.add<JsonObject>();
    m["Name"] = "CoverMoving";
    m["Value"] = _cover.isPresent() && _cover.isMoving();
    send(d);
}

void AlpacaServer::handleCalibratorOn()
{
    if (!_server->hasArg("Brightness")) { _server->send(400, "text/plain", "Missing Brightness"); return; }
    String s = _server->arg("Brightness");
    s.trim();
    bool numeric = s.length() > 0;
    for (size_t i = 0; i < s.length(); i++)
        if (!isDigit(s[i]) && !(i == 0 && s[i] == '-')) numeric = false;
    if (!numeric) { _server->send(400, "text/plain", "Invalid Brightness"); return; }

    long b = s.toInt();
    if (b < 0 || b > 255) { sendError(ERR_INVALID_VALUE, "Brightness must be 0..255"); return; }

    // El brillo antes que la luz, para no dar un fogonazo con el anterior.
    _panel.setBrightness((int)b);
    _panel.turnOn();
    if (!_panel.isOn()) { sendError(ERR_INVALID_OPERATION, "The cover is not closed"); return; }
    sendError(0, "");
}

void AlpacaServer::handleCoverAction(void (AlpacaServer::*fn)())
{
    if (!_cover.isPresent()) { sendError(ERR_NOT_IMPLEMENTED, "This panel has no cover"); return; }
    (this->*fn)();
    sendError(0, "");
}

// Las mismas reglas que >O, >C y >H: la luz se apaga antes de mover.
void AlpacaServer::doOpen() { _panel.turnOff(); _cover.open(); }

void AlpacaServer::doClose()
{
    if (_cover.getState() != COVER_CLOSED) _panel.turnOff();
    _cover.close();
}

void AlpacaServer::doHalt() { _cover.halt(); _panel.turnOff(); }

// ---------------------------------------------------------------------------
// Pagina de configuracion
// ---------------------------------------------------------------------------

bool AlpacaServer::serveFile(String path)
{
    if (path.endsWith("/")) path += "setup.html";
    if (path == "/favicon.ico") path = "/LogoAstroK.svg";

    String type = "text/plain";
    if (path.endsWith(".html")) type = "text/html";
    else if (path.endsWith(".css")) type = "text/css";
    else if (path.endsWith(".js")) type = "application/javascript";
    else if (path.endsWith(".json")) type = "application/json";
    else if (path.endsWith(".svg")) type = "image/svg+xml";
    else if (path.endsWith(".png")) type = "image/png";

    if (!LittleFS.exists(path)) return false;
    File f = LittleFS.open(path, "r");
    _server->sendHeader("Cache-Control", "max-age=600");
    _server->streamFile(f, type);
    f.close();
    return true;
}

void AlpacaServer::handleGetConfig()
{
    _server->send(200, "application/json", Settings::json());
}

void AlpacaServer::handleSetConfig()
{
    if (!_server->hasArg("plain")) { _server->send(400, "text/plain", "Body not received"); return; }
    if (!Settings::merge(_server->arg("plain"))) { _server->send(400, "text/plain", "Invalid JSON"); return; }
    _server->send(200, "application/json", "{\"status\":\"ok\"}");
}

void AlpacaServer::handleWifiScan()
{
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_FAILED) {
        WiFi.scanNetworks(true);
        _server->send(202, "application/json", "{\"status\":\"scanning\"}");
        return;
    }
    if (n == WIFI_SCAN_RUNNING) {
        _server->send(202, "application/json", "{\"status\":\"scanning\"}");
        return;
    }

    JsonDocument d;
    JsonArray list = d.to<JsonArray>();
    for (int i = 0; i < n; i++) {
        JsonObject o = list.add<JsonObject>();
        o["ssid"] = WiFi.SSID(i);
        o["rssi"] = WiFi.RSSI(i);
        o["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    }
    WiFi.scanDelete();
    String out;
    serializeJson(d, out);
    _server->send(200, "application/json", out);
}

void AlpacaServer::handleState()
{
    JsonDocument d;
    d["firmware"] = FW_VERSION;
    d["variant"] = FW_VARIANT;
    d["name"] = Settings::deviceName();
    d["network"] = networkText();
    d["brightness"] = _panel.getBrightness();
    d["on"] = _panel.isOn();
    d["cover"] = _cover.isPresent();
    if (_cover.isPresent()) {
        d["coverState"] = (int)_cover.getState();
        d["moving"] = _cover.isMoving();
        d["pulse"] = _cover.getPulse();
        d["closed"] = _cover.getClosedPulse();
        d["open"] = _cover.getOpenPulse();
    }
    String out;
    serializeJson(d, out);
    _server->send(200, "application/json", out);
}

// Las mismas reglas que >U, >Q1 y >Q2.
void AlpacaServer::handleServo()
{
    if (!_cover.isPresent()) { _server->send(400, "text/plain", "This panel has no cover"); return; }
    String action = _server->arg("action");
    bool ok = false;
    if (action == "jog") {
        long us = _server->arg("us").toInt();
        if (us >= SERVO_MIN_US && us <= SERVO_MAX_US) {
            _panel.turnOff();
            ok = _cover.jog((int)us);
        }
    } else if (action == "saveclosed") {
        ok = _cover.saveClosed();
    } else if (action == "saveopen") {
        _panel.turnOff();
        ok = _cover.saveOpen();
    }
    if (ok) handleState();
    else _server->send(409, "text/plain", "Not done");
}
