#include "Settings.h"
#include "Config.h"
#include "BleLink.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_mac.h>

static Preferences prefs;

void Settings::begin()
{
    prefs.begin("akpanel", false);
    // isKey antes de getString: leer una clave que no existe saca un error
    // por Serial, que es tambien el canal del protocolo.
    if (prefs.isKey("config")) return;

    JsonDocument doc;
    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["enabled"] = DEFAULT_WIFI_ENABLED;
    wifi["timeout_ms"] = DEFAULT_WIFI_TIMEOUT_MS;
    wifi["retries"] = DEFAULT_WIFI_RETRIES;
    wifi["ap_name"] = deviceName();
    wifi["ap_password"] = DEFAULT_WIFI_AP_PASSWORD;
    doc["ble"]["enabled"] = DEFAULT_BLE_ENABLED;

    String out;
    serializeJson(doc, out);
    prefs.putString("config", out);
}

String Settings::json()
{
    return prefs.isKey("config") ? prefs.getString("config", "{}") : String("{}");
}

bool Settings::save(const String& json)
{
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok || !doc.is<JsonObject>()) return false;
    String out;
    serializeJson(doc, out);
    return prefs.putString("config", out) > 0;
}

bool Settings::merge(const String& parcial)
{
    JsonDocument nuevo;
    if (deserializeJson(nuevo, parcial) != DeserializationError::Ok || !nuevo.is<JsonObject>()) return false;

    JsonDocument actual;
    deserializeJson(actual, json());
    if (!actual.is<JsonObject>()) actual.to<JsonObject>();
    for (JsonPair kv : nuevo.as<JsonObject>()) actual[kv.key()] = kv.value();

    String out;
    serializeJson(actual, out);
    return prefs.putString("config", out) > 0;
}

void Settings::factoryReset()
{
    prefs.remove("config");
    bleLink.borrarPin();
}

static bool leerBool(const char* seccion, bool porDefecto)
{
    JsonDocument doc;
    if (deserializeJson(doc, Settings::json()) != DeserializationError::Ok) return porDefecto;
    return doc[seccion]["enabled"] | porDefecto;
}

bool Settings::wifiEnabled() { return leerBool("wifi", DEFAULT_WIFI_ENABLED); }

bool Settings::bleEnabled() { return leerBool("ble", DEFAULT_BLE_ENABLED); }

String Settings::deviceName()
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char nombre[24];
    snprintf(nombre, sizeof(nombre), DEVICE_NAME_PREFIX "%02X%02X%02X", mac[3], mac[4], mac[5]);
    return String(nombre);
}
