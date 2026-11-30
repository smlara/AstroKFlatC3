#include "FirmwareUpdate.h"
#include <Update.h>
#include <LittleFS.h>
#include "mbedtls/base64.h"

// La app reintenta cada trozo unos segundos y espera 15 s a >WE: pasado
// esto sin noticias ya no va a volver.
#define UPDATE_ABANDON_MS 30000

// El flush hace falta: el USB nativo del C3 puede retener una respuesta corta
// hasta la siguiente, y la app espera cada una para mandar el trozo siguiente.
void FirmwareUpdate::answer(const char* error)
{
    Print& out = *_out;
    out.print("*W");
    if (error) {
        out.print("ER:");
        out.print(error);
    } else {
        out.print("OK");
    }
    out.print("\n");
    out.flush();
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

void FirmwareUpdate::process(const char* data, bool busy, Print& out)
{
    _out = &out;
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
        String md5 = comma ? String(comma + 1) : String();
        bool web = md5.endsWith(",W");
        if (web) md5.remove(md5.length() - 2);
        if (size <= 0 || md5.length() != 32) { answer("PARAMS"); return; }

        // Con la web montada el servidor podria leer ficheros a medio
        // escribir; tras >WE se reinicia y se vuelve a montar.
        if (web) LittleFS.end();
        _web = web;
        if (!Update.begin((size_t)size, web ? U_SPIFFS : U_FLASH)) { answer(Update.errorString()); return; }
        if (!Update.setMD5(md5.c_str())) { reset(); answer("MD5"); return; }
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
        if (offset == 0 && !_web) {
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

    case 'F': {
        if (!Update.isRunning()) { answer("NOT_STARTED"); return; }
        // Con offset 0 seria el principio del programa y se saltaria la
        // comprobacion del chip de >WD.
        if (!_web) { answer("PARAMS"); return; }
        if (!comma) { answer("PARAMS"); return; }
        size_t offset = (size_t)strtoul(params, NULL, 16);
        size_t n = (size_t)strtoul(comma + 1, NULL, 16);
        if (offset != _received) { answer("OFFSET"); return; }
        if (n == 0 || n > 0x10000) { answer("PARAMS"); return; }
        if (_received + n > _size) { reset(); answer("WRITE"); return; }

        static uint8_t empty[1024];
        static bool emptyReady = false;
        if (!emptyReady) { memset(empty, 0xFF, sizeof(empty)); emptyReady = true; }
        for (size_t done = 0; done < n; ) {
            size_t t = min(n - done, sizeof(empty));
            if (Update.write(empty, t) != t) { reset(); answer("WRITE"); return; }
            done += t;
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
        out.print("*W");
        out.print((unsigned long)_received, HEX);
        out.print("\n");
        out.flush();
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
