#include "Cover.h"
#include "Config.h"

Cover::Cover(uint8_t pin)
    : _pin(pin), _present(false), _moving(false), _settling(false), _state(COVER_UNKNOWN),
      _targetState(COVER_UNKNOWN), _pulse(0), _startPulse(0), _targetPulse(0), _closedPulse(0),
      _openPulse(0), _startTime(0)
{
}

void Cover::begin()
{
    // Senal a nivel bajo cuanto antes: sin pulsos el servo no se mueve.
    digitalWrite(_pin, LOW);
    pinMode(_pin, OUTPUT);

    pinMode(PIN_COVER_JUMPER, INPUT_PULLUP);
    delay(10);
    _present = (digitalRead(PIN_COVER_JUMPER) == LOW);
    if (!_present) return;

    ledcSetup(SERVO_CHANNEL, SERVO_FREQ_HZ, SERVO_BITS);
    ledcWrite(SERVO_CHANNEL, 0);
    ledcAttachPin(_pin, SERVO_CHANNEL);

    // Abrir el puerto USB reinicia el C3, asi que el estado se guarda. Si se
    // reinicio a mitad de un movimiento, lo guardado es COVER_UNKNOWN.
    _prefs.begin("cover", false);
    _pulse = _prefs.getInt("pulse", 0);
    _closedPulse = _prefs.getInt("closed", 0);
    _openPulse = _prefs.getInt("open", 0);
    _state = (CoverState)_prefs.getUChar("state", COVER_UNKNOWN);
}

void Cover::closeAtStartup()
{
    // Siempre, aunque conste como cerrada: lo guardado puede no ser cierto
    // (tapa movida a mano o reinicio a mitad de un movimiento). Arranca desde
    // el ultimo pulso guardado; si no lo hay, va directo.
    if (!_present || _closedPulse == 0) return;

    moveTo(_closedPulse, COVER_CLOSED);
}

void Cover::update()
{
    if (!_moving) return;

    unsigned long elapsed = millis() - _startTime;

    if (_settling) {
        if (elapsed >= SERVO_SETTLE_MS) {
            release();
            _prefs.putInt("pulse", _pulse);
            setState(_targetState);
        }
        return;
    }

    unsigned long distance = abs(_targetPulse - _startPulse);
    unsigned long advance = elapsed * SERVO_SPEED_US_S / 1000;

    if (advance >= distance) {
        writePulse(_targetPulse);
        _settling = true;
        _startTime = millis();
    } else {
        writePulse(_startPulse + (_targetPulse > _startPulse ? (int)advance : -(int)advance));
    }
}

bool Cover::isPresent() {
    return _present;
}

bool Cover::isMoving() {
    return _moving;
}

CoverState Cover::getState() {
    return _state;
}

void Cover::open() {
    goTo(_openPulse, COVER_OPEN);
}

void Cover::close() {
    goTo(_closedPulse, COVER_CLOSED);
}

void Cover::halt()
{
    if (!_moving) return;

    release();
    _prefs.putInt("pulse", _pulse);
}

bool Cover::jog(int us)
{
    if (!_present || us < SERVO_MIN_US || us > SERVO_MAX_US) return false;

    moveTo(us, COVER_UNKNOWN);
    return true;
}

bool Cover::saveClosed()
{
    if (!_present || _moving || _pulse == 0) return false;

    _closedPulse = _pulse;
    _prefs.putInt("closed", _closedPulse);
    setState(COVER_CLOSED);
    return true;
}

bool Cover::saveOpen()
{
    if (!_present || _moving || _pulse == 0) return false;

    _openPulse = _pulse;
    _prefs.putInt("open", _openPulse);
    setState(COVER_OPEN);
    return true;
}

int Cover::getPulse() {
    return _pulse;
}

int Cover::getClosedPulse() {
    return _closedPulse;
}

int Cover::getOpenPulse() {
    return _openPulse;
}

void Cover::goTo(int us, CoverState state)
{
    if (!_present) return;

    // Hasta tener los dos extremos no se mueve: forzaria la mecanica.
    if (_closedPulse == 0 || _openPulse == 0) {
        if (!_moving) setState(COVER_ERROR);
        return;
    }

    // Ya esta ahi, o ya va hacia ahi.
    if ((_moving ? _targetState : _state) == state) return;

    moveTo(us, state);
}

void Cover::moveTo(int us, CoverState stateOnArrival)
{
    // La primera vez no se sabe donde esta el servo: va directo, sin rampa.
    _startPulse = (_pulse != 0) ? _pulse : us;
    _targetPulse = us;
    _targetState = stateOnArrival;
    _settling = false;
    _moving = true;
    setState(COVER_UNKNOWN);
    _startTime = millis();
    writePulse(_startPulse);
}

void Cover::setState(CoverState state)
{
    if (_state == state) return;
    _state = state;
    _prefs.putUChar("state", state);
}

void Cover::writePulse(int us)
{
    _pulse = us;
    ledcWrite(SERVO_CHANNEL, (((uint32_t)us * SERVO_FREQ_HZ) << SERVO_BITS) / 1000000UL);
}

void Cover::release()
{
    ledcWrite(SERVO_CHANNEL, 0);
    _moving = false;
    _settling = false;
}
