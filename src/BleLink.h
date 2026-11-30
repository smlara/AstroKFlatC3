#ifndef BLE_LINK_H
#define BLE_LINK_H

#include <Arduino.h>

/*
 * Canal BLE para el protocolo del panel (las mismas ordenes >X que por USB,
 * una por linea). Servicio Nordic UART, como el enfocador/rotador AstroK: el
 * cliente escribe en RX y las respuestas le llegan como notificaciones de TX.
 *
 *   Servicio 6E400001-B5A3-F393-E0A9-E50E24DCCA9E
 *   RX       6E400002-...  (write, write without response)
 *   TX       6E400003-...  (notify)
 *
 * Es un Stream para que Alnitak lo trate igual que a Serial. NimBLE entrega
 * lo recibido en su propia tarea: aqui solo se guarda en un buffer, y la
 * orden se ejecuta cuando loop() la lee. Asi nada toca la luz ni el servo
 * desde otra tarea. Una sola conexion a la vez. Lo escrito sale al llegar el
 * '\n' que cierra cada respuesta, o con flush().
 *
 * Acceso: sin emparejamiento BLE. Un PIN de 4 cifras en NVS: cada conexion
 * BLE tiene que darlo con >AA<pin> antes de que se le acepte ninguna otra
 * orden. Sin PIN guardado, el primero que llega se queda como PIN. Por USB no
 * se pide nunca, y por USB se puede ver, cambiar o borrar (>AP, >AR). El
 * enlace no va cifrado: evita que cualquiera con un movil encienda el panel o
 * abra la tapa, no que alguien escuche.
 *
 * El anuncio lleva datos de fabricante 0xFFFF 'A' 'K' 'P' (P de panel), para
 * que la app lo distinga de un enfocador o rotador AstroK sin conectar.
 */
class BleLink : public Stream {
public:
    // nombre: el que se anuncia, p. ej. "AstroKPanel_7BD6A0".
    void begin(const String& nombre);
    bool activo() const;
    bool conectado() const;

    // PIN de acceso. Sin PIN guardado, pin() devuelve "".
    bool pinDefinido() const;
    String pin() const;
    // Guarda un PIN nuevo (4 cifras). false si no tiene ese formato.
    bool fijarPin(const String& pin);
    void borrarPin();
    static bool pinValido(const String& pin);

    // La conexion actual ya ha dado el PIN.
    bool autenticado() const;
    // >AA<pin>. Sin PIN guardado, este se queda como PIN. Tras varios fallos
    // seguidos corta la conexion, para que probar los 10000 no salga gratis.
    bool autenticar(const String& pin);

    int available() override;
    int read() override;
    int peek() override;
    size_t write(uint8_t c) override;
    size_t write(const uint8_t* buf, size_t n) override;
    void flush() override;
};

extern BleLink bleLink;

#endif
