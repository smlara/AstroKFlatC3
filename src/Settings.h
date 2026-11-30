#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>

/*
 * Configuracion del equipo: un JSON en NVS (espacio "akpanel", clave
 * "config"), el mismo esquema que el enfocador/rotador AstroK:
 *
 *   {
 *     "wifi": { "enabled": true, "timeout_ms": 1000, "retries": 10,
 *               "ap_name": "AstroKPanel_7BD6A0", "ap_password": "12345678",
 *               "networks": [ { "ssid": "...", "password": "..." } ] },
 *     "ble":  { "enabled": true }
 *   }
 *
 * Lo leen y escriben la web (/api/setup/config) y la app por USB o BLE
 * (>NG, >NS). Los cambios de red se aplican al reiniciar. La calibracion del
 * servo va aparte (espacio "cover") y el PIN de BLE tambien (espacio "ble"):
 * guardar la configuracion no los toca.
 */
namespace Settings {
    // Abre NVS y crea la configuracion por defecto si no hay ninguna.
    void begin();

    String json();
    // Valida el JSON y lo guarda. false si no es un objeto JSON.
    bool save(const String& json);
    // Mezcla las claves de primer nivel de parcial sobre la guardada (lo que
    // hace la web: asi conserva secciones que no conoce).
    bool merge(const String& parcial);
    // Borra la configuracion y el PIN de BLE. El siguiente arranque recrea
    // los valores por defecto.
    void factoryReset();

    bool wifiEnabled();
    bool bleEnabled();

    // "AstroKPanel_" + los 6 ultimos hex de la MAC de estacion: nombre del AP
    // por defecto y del anuncio BLE, para reconocerlos como el mismo equipo.
    String deviceName();
}

#endif
