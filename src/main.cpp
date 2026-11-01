#include <Arduino.h>
#include "Config.h"
#include "Alnitak.h"
#include "ManualEncoder.h"
#include "ExternalDisplay.h"

/*
 * Cableado: ver Config.h. MOSFET de la tira en GPIO5, OLED en GPIO8/9,
 * encoder en GPIO1/3/0. Tira de 5 V.
 */

Alnitak alnitak(PIN_LED_PWM);
ManualEncoder encoder;
ExternalDisplay display;

int lastBrightness = -1;
bool lastIsOn = false;
int lastIncrement = -1;

void setup() {
    Serial.begin(115200);

    alnitak.begin();

    // Arranca con brillo 0 y el panel encendido
    alnitak.setBrightness(0);
    alnitak.turnOn();

    encoder.begin();
    display.begin();

    display.showWelcome("ASTROKFLAT", FW_VERSION);
    delay(3000);

    display.update(alnitak.getBrightness(), encoder.getIncrement(), alnitak.isOn());
}

void loop() {
    // 1. Protocolo Alnitak por USB
    alnitak.process();

    // 2. Giro del encoder: el delta es un incremento en % (1 o 10)
    int delta = encoder.getDelta();

    if (delta != 0) {
        int currentPct = round((alnitak.getBrightness() / 255.0) * 100.0);
        int newPct = constrain(currentPct + delta, 0, 100);
        alnitak.setBrightness(round((newPct / 100.0) * 255.0));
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

    if (currentBrightness != lastBrightness || currentIsOn != lastIsOn || currentIncrement != lastIncrement) {
        display.update(currentBrightness, currentIncrement, currentIsOn);

        lastBrightness = currentBrightness;
        lastIsOn = currentIsOn;
        lastIncrement = currentIncrement;
    }
}
