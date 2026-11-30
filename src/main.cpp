#include <Arduino.h>
#include <esp_log.h>
#include "Config.h"
#include "Cover.h"
#include "Alnitak.h"
#include "ManualEncoder.h"
#include "ExternalDisplay.h"
#include "FirmwareUpdate.h"
#include "Settings.h"
#include "BleLink.h"
#include "AlpacaServer.h"

/*
 * Cableado: ver Config.h. XY-MOS del panel EL en GPIO5, OLED en GPIO8/9,
 * encoder en GPIO1/3/0, servo de la tapa en GPIO6 y su jumper en GPIO4.
 * Panel electroluminiscente con su inversor de 5 V.
 *
 * Desde 2.0 el panel tambien se maneja por Bluetooth (mismo protocolo que
 * por USB) y por WiFi (ASCOM Alpaca y pagina de configuracion).
 */

Cover cover(PIN_SERVO);
ManualEncoder encoder;
ExternalDisplay display;
FirmwareUpdate updater;
Alnitak alnitak(PIN_LED_PWM, cover, updater);
AlpacaServer network(alnitak, cover, display);

int lastBrightness = -1;
bool lastIsOn = false;
int lastIncrement = -1;
const char* lastCover = "";

const char* coverText() {
    if (!cover.isPresent()) return "";
    if (cover.isMoving()) return "MOVING";
    switch (cover.getState()) {
    case COVER_CLOSED: return "CLOSED";
    case COVER_OPEN: return "OPEN";
    case COVER_ERROR: return "NOT CALIB";
    default: return "COVER ?";
    }
}

// Abrir el USB reinicia el C3 y la app pregunta enseguida: durante las
// esperas del arranque (bienvenida, WiFi) se sigue atendiendo el protocolo.
void serviceBoot() {
    alnitak.process();
    cover.update();
}

void waitServing(unsigned long ms) {
    unsigned long start = millis();
    while (millis() - start < ms) {
        serviceBoot();
        network.loop();
        delay(5);
    }
}

void setup() {
    cover.begin();
    // Los trozos de la actualizacion de firmware llegan de 1,4 KB en 1,4 KB.
    Serial.setRxBufferSize(2048);
    Serial.begin(115200);
    // Ni el registro de ESP-IDF (WiFi, BLE): el USB es solo del protocolo.
    esp_log_level_set("*", ESP_LOG_NONE);

    alnitak.begin();

    // Arranca con brillo 0 y el panel encendido; con tapa, apagado hasta un >L
    alnitak.setBrightness(0);
    if (!cover.isPresent()) {
        alnitak.turnOn();
    }

    encoder.begin();
    display.begin();
    Settings::begin();

    // Encoder pulsado al arrancar: AP aunque el WiFi este apagado o haya
    // redes guardadas. Es la salida cuando no se sabe como llegar al equipo.
    delay(10);
    bool forceAP = digitalRead(PIN_ENC_SW) == LOW;

    // BLE antes que la WiFi: se puede conectar mientras esta arranca.
    if (Settings::bleEnabled()) bleLink.begin(Settings::deviceName());

    display.showWelcome(forceAP ? "FORCE AP" : "ASTROKFLAT", FW_VERSION);
    waitServing(forceAP ? 1000 : 2000);

    network.setTickCallback(serviceBoot);
    network.begin(forceAP);
    if (network.wifiActive()) {
        display.showWelcome("NETWORK", network.networkText());
        waitServing(3000);
    }

    display.update(alnitak.getBrightness(), encoder.getIncrement(), alnitak.isOn(), coverText());
}

void loop() {
    // 1. Protocolo por USB y BLE, y la red
    alnitak.process();
    network.loop();
    cover.update();

    // Durante una actualizacion de firmware solo se ensena el avance.
    int progress = updater.progress();
    if (progress >= 0) {
        static int lastProgress = -1;
        if (progress / 5 != lastProgress / 5) {
            display.showWelcome(updater.isWeb() ? "WEB" : "UPDATING", String(progress) + " %");
            lastProgress = progress;
        }
        lastBrightness = -1;
        return;
    }

    // 2. Giro del encoder: el delta es un incremento en % (1 o 10)
    int delta = encoder.getDelta();

    if (delta != 0) {
        int currentPct = round((alnitak.getBrightness() / 255.0) * 100.0);
        int newPct = constrain(currentPct + delta, 0, 100);
        alnitak.setBrightness(round((newPct / 100.0) * 255.0));
    }

    // Parada de emergencia: pulsar el encoder con la tapa en movimiento
    if (cover.isMoving() && encoder.isPressed()) {
        cover.halt();
        encoder.cancelPress();
    }

    // 3. Pulsador: largo enciende/apaga; el corto ya cambia el paso en ManualEncoder
    if (encoder.checkLongPress()) {
        if (alnitak.isOn()) {
            alnitak.turnOff();
        } else {
            alnitak.turnOn();
        }
    } else if (encoder.checkShortPress()) {
    }

    // 4. Refrescar la pantalla solo si cambia el estado
    int currentBrightness = alnitak.getBrightness();
    bool currentIsOn = alnitak.isOn();
    int currentIncrement = encoder.getIncrement();

    const char* currentCover = coverText();

    if (currentBrightness != lastBrightness || currentIsOn != lastIsOn || currentIncrement != lastIncrement ||
        strcmp(currentCover, lastCover) != 0) {
        display.update(currentBrightness, currentIncrement, currentIsOn, currentCover);

        lastBrightness = currentBrightness;
        lastIsOn = currentIsOn;
        lastIncrement = currentIncrement;
        lastCover = currentCover;
    }
}
