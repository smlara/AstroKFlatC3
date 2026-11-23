#include "ExternalDisplay.h"
#include "Config.h"

ExternalDisplay::ExternalDisplay()
    : display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET), _enabled(false) {}

void ExternalDisplay::begin()
{
    Wire.begin(PIN_SDA, PIN_SCL);
    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
    {
        Serial.println(F("OLED not found. Continuing without display..."));
        _enabled = false;
        return;
    }

    _enabled = true;
    display.clearDisplay();
    display.setRotation(0);
    display.setTextColor(SSD1306_WHITE);
    display.display();
}

void ExternalDisplay::update(int brightness, int increment, bool isOn, const char* cover)
{
    if (!_enabled)
        return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    int percentage = (int)((brightness / 255.0) * 100.0 + 0.5);

    display.setCursor(10, 14);
    display.setTextSize(4);

    if (!isOn) {
        display.print(F("OFF"));
    } else {
        display.print(percentage);
        display.setTextSize(2);
        display.print(F("%"));
    }

    display.setTextSize(1);
    display.setCursor(0, 56);
    display.print(cover);
    display.setCursor(94, 56);
    display.print(F("[x"));
    display.print(increment);
    display.print(F("]"));

    display.display();
}

void ExternalDisplay::showWelcome(String title, String version)
{
    if (!_enabled)
        return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    display.setTextSize(2);
    display.setCursor(0, 0);
    display.println(title);

    display.setTextSize(1);
    display.print(F("v"));
    display.print(version);

    display.display();
}
