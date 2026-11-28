#include "FirmwareUpdate.h"
#include <Update.h>
#include "mbedtls/base64.h"

// El driver reintenta cada trozo unos segundos y espera 15 s a >WE: pasado
// esto sin noticias ya no va a volver.
#define UPDATE_ABANDON_MS 30000

// El flush hace falta: el USB nativo del C3 puede retener una respuesta corta
// hasta la siguiente, y el driver espera cada una para mandar el trozo siguiente.
static void answer(const char* error)
{
    Serial.print("*W");
    if (error) {
        Serial.print("ER:");
        Serial.print(error);
    } else {
        Serial.print("OK");
    }
    Serial.print("\n");
    Serial.flush();
}

void FirmwareUpdate::reset()
{
    if (Update.isRunning()) Update.abort();
    _size = 0;
    _received = 0;
}

int FirmwareUpdate::progress()
{
    if (!Update.isRunning() || _size == 0) return -1;
    if (millis() - _lastMs > UPDATE_ABANDON_MS) {
        reset();
        return -1;
    }
    return (int)(100ULL * _received / _size);
}

void FirmwareUpdate::process(const char* data, bool busy)
{
    char op = data[0];
    const char* params = data[0] ? data + 1 : data;
    const char* comma = strchr(params, ',');

    switch (op)
    {
    case 'B': {
        reset();
        // El reinicio del final pararia la tapa a medias.
        if (busy) { answer("MOVING"); return; }

        long size = comma ? atol(params) : 0;
        if (size <= 0 || !comma || strlen(comma + 1) != 32) { answer("PARAMS"); return; }
        if (!Update.begin((size_t)size, U_FLASH)) { answer(Update.errorString()); return; }
        if (!Update.setMD5(comma + 1)) { reset(); answer("MD5"); return; }
        _size = (size_t)size;
        _lastMs = millis();
        answer(nullptr);
        break;
    }

    case 'D': {
        if (!Update.isRunning()) { answer("NOT_STARTED"); return; }
        if (!comma) { answer("PARAMS"); return; }
        size_t offset = (size_t)strtoul(params, NULL, 16);
        if (offset != _received) { answer("OFFSET"); return; }

        // Trozos de 1024 bytes (1368 caracteres de base64); margen de sobra.
        static uint8_t buf[1536];
        size_t n = 0;
        const char* b64 = comma + 1;
        if (mbedtls_base64_decode(buf, sizeof(buf), &n, (const unsigned char*)b64, strlen(b64)) != 0 || n == 0) {
            answer("BASE64");
            return;
        }

        // La cabecera lleva el chip para el que se compilo. La de otro chip se
        // graba sin quejarse, pero el bootloader la rechaza y el equipo se
        // queda reiniciandose: se para aqui, antes de escribir nada.
        if (offset == 0) {
            uint16_t chip = (n >= 14) ? (uint16_t)(buf[12] | (buf[13] << 8)) : 0xFFFF;
            if (buf[0] != 0xE9 || chip != CONFIG_IDF_FIRMWARE_CHIP_ID) {
                reset();
                answer("CHIP");
                return;
            }
        }

        if (_received + n > _size || Update.write(buf, n) != n) {
            reset();
            answer("WRITE");
            return;
        }
        _received += n;
        _lastMs = millis();
        answer(nullptr);
        break;
    }

    case 'E':
        if (!Update.isRunning()) { answer("NOT_STARTED"); return; }
        if (_received != _size) { reset(); answer("SIZE"); return; }
        if (!Update.end()) { answer(Update.errorString()); return; }
        answer(nullptr);
        delay(300);
        ESP.restart();
        break;

    case 'S':
        if (!Update.isRunning()) { answer("NOT_STARTED"); return; }
        Serial.print("*W");
        Serial.print((unsigned long)_received, HEX);
        Serial.print("\n");
        Serial.flush();
        break;

    case 'A':
        reset();
        answer(nullptr);
        break;

    default:
        answer("PARAMS");
        break;
    }
}
