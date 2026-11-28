#ifndef COVER_H
#define COVER_H

#include <Arduino.h>
#include <Preferences.h>

// Tapa movida por un servo, sin realimentacion: la posicion es la ultima
// ordenada. Los valores del enum son el digito C de la respuesta a >S.
enum CoverState {
    COVER_UNKNOWN = 0,
    COVER_CLOSED = 1,
    COVER_OPEN = 2,
    COVER_ERROR = 3     // se pidio mover sin calibrar
};

class Cover {
public:
    explicit Cover(uint8_t pin);

    // Lee el jumper. No mueve el servo.
    void begin();

    // Lleva la tapa a la posicion de cerrada, este donde este. Llamar al
    // final de setup(): la rampa cuenta el tiempo desde que empieza.
    void closeAtStartup();

    // Avanza la rampa; llamar en cada vuelta de loop().
    void update();

    bool isPresent();
    bool isMoving();
    CoverState getState();

    void open();
    void close();

    // Parada de emergencia: deja de mandar pulsos y la posicion no se da por buena.
    void halt();

    // Calibracion: mover a un pulso concreto (us) y guardar la posicion actual.
    bool jog(int us);
    bool saveClosed();
    bool saveOpen();

    // 0 = sin definir
    int getPulse();
    int getClosedPulse();
    int getOpenPulse();

private:
    uint8_t _pin;
    bool _present;
    bool _moving;
    bool _settling;
    CoverState _state;
    CoverState _targetState;

    int _pulse;
    int _startPulse;
    int _targetPulse;
    int _closedPulse;
    int _openPulse;
    unsigned long _startTime;

    Preferences _prefs;

    void goTo(int us, CoverState state);
    void moveTo(int us, CoverState stateOnArrival);
    void setState(CoverState state);
    void writePulse(int us);
    void release();
};

#endif
