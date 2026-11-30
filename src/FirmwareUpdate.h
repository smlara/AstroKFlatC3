#ifndef FIRMWARE_UPDATE_H
#define FIRMWARE_UPDATE_H

#include <Arduino.h>

// Actualizacion del firmware por USB o BLE, con la orden propia >W (fuera del
// protocolo Alnitak). El programa va a la particion OTA que no esta en uso:
// hasta el final, con el MD5 comprobado, no se cambia la de arranque, asi que
// si el envio se corta el equipo sigue con el firmware de antes.
//
//   >WB<tamano>,<md5>     empieza. tamano en decimal, md5 en 32 hex.
//   >WB<tamano>,<md5>,W   lo mismo para la web: la imagen LittleFS va a la
//                         particion de datos (desde 2.0; la 1.x contesta
//                         ER:PARAMS).
//   >WD<offset>,<b64>     un trozo. offset en hex: tiene que ser el siguiente
//                         byte esperado, asi no se repite ni se salta nada.
//   >WF<offset>,<n>       n bytes a 0xFF (hex, hasta 64 KB) sin mandarlos: la
//                         imagen LittleFS es casi toda flash vacia. Solo web.
//   >WE                   termina: comprueba el MD5 y reinicia.
//   >WA                   cancela.
//   >WS                   bytes escritos hasta ahora, en hex.
//
// Respuestas: *WOK, *WER:<motivo> o, a >WS, *W<hex>. La app no manda un
// trozo hasta tener la respuesta al anterior; si una se pierde, pregunta con
// >WS donde esta de verdad.
//
// La web no tiene la misma red de seguridad: hay una sola particion y se
// escribe encima. Si se corta, LittleFS.begin(true) la formatea al arrancar y
// la pagina sale vacia hasta repetir la actualizacion; el programa y la
// configuracion (NVS) no se tocan.
class FirmwareUpdate {
public:
    // busy: el equipo esta haciendo algo que no se debe cortar (la tapa
    // moviendose). Solo se mira al empezar. out: canal de la respuesta.
    void process(const char* data, bool busy, Print& out);

    // -1 si no hay ninguna en marcha; si no, el porcentaje. Cancela la que
    // lleve demasiado tiempo sin noticias.
    int progress();
    bool isWeb() const { return _web; }

private:
    size_t _size = 0;
    size_t _received = 0;
    unsigned long _lastMs = 0;
    bool _web = false;
    Print* _out = nullptr;

    void reset();
    void answer(const char* error);
};

#endif
