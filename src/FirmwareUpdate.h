#ifndef FIRMWARE_UPDATE_H
#define FIRMWARE_UPDATE_H

#include <Arduino.h>

// Actualizacion del firmware por USB, con la orden propia >W (fuera del
// protocolo Alnitak). La imagen va a la particion OTA que no esta en uso:
// hasta el final, con el MD5 comprobado, no se cambia la de arranque, asi que
// si el envio se corta el equipo sigue con el firmware de antes.
//
//   >WB<tamano>,<md5>    empieza. tamano en decimal, md5 en 32 hex.
//   >WD<offset>,<b64>    un trozo. offset en hex: tiene que ser el siguiente
//                        byte esperado, asi no se repite ni se salta nada.
//   >WE                  termina: comprueba el MD5 y reinicia con la nueva.
//   >WA                  cancela.
//   >WS                  bytes escritos hasta ahora, en hex.
//
// Respuestas: *WOK, *WER:<motivo> o, a >WS, *W<hex>. El driver no manda un
// trozo hasta tener la respuesta al anterior; si una se pierde, pregunta con
// >WS donde esta de verdad.
class FirmwareUpdate {
public:
    // busy: el equipo esta haciendo algo que no se debe cortar (la tapa
    // moviendose). Solo se mira al empezar.
    void process(const char* data, bool busy);

    // -1 si no hay ninguna en marcha; si no, el porcentaje. Cancela la que
    // lleve demasiado tiempo sin noticias.
    int progress();

private:
    size_t _size = 0;
    size_t _received = 0;
    unsigned long _lastMs = 0;

    void reset();
};

#endif
