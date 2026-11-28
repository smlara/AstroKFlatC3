#include <Arduino.h>
#include "Config.h"
#include "Cover.h"
#include "Alnitak.h"
#include "ManualEncoder.h"
#include "ExternalDisplay.h"
#include "FirmwareUpdate.h"

/*
 * Cableado: ver Config.h. XY-MOS del panel EL en GPIO5, OLED en GPIO8/9,
 * encoder en GPIO1/3/0, servo de la tapa en GPIO6 y su jumper en GPIO4.
 * Panel electroluminiscente con su inversor de 5 V.
 */

Cover cover(PIN_SERVO);
ManualEncoder encoder;
ExternalDisplay display;
FirmwareUpdate updater;
Alnitak alnitak(PIN_LED_PWM, cover, updater);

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

void setup() {
    cover.begin();
    // Los trozos de la actualizacion de firmware llegan de 1,4 KB en 1,4 KB.
    Serial.setRxBufferSize(2048);
    Serial.begin(115200);

    alnitak.begin();

    // Arranca con brillo 0 y el panel encendido; con tapa, apagado hasta un >L
    alnitak.setBrightness(0);
    if (!cover.isPresent()) {
        alnitak.turnOn();
    }

    encoder.begin();
    display.begin();

    display.showWelcome("ASTROKFLAT", FW_VERSION);
    delay(3000);

    display.update(alnitak.getBrightness(), encoder.getIncrement(), alnitak.isOn(), coverText());
}

void loop() {
    // 1. Protocolo Alnitak por USB
    alnitak.process();
    cover.update();

    // Durante una actualizacion de firmware solo se ensena el avance.
    int progress = updater.progress();
    if (progress >= 0) {
        static int lastProgress = -1;
        if (progress / 5 != lastProgress / 5) {
            display.showWelcome("UPDATING", String(progress) + " %");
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
