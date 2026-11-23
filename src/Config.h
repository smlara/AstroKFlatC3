#ifndef CONFIG_H
#define CONFIG_H

// Pines de la placa AstroK (ESP32-C3 SuperMini). El TMC2209 no se monta, asi
// que STEP queda libre y se usa como salida PWM hacia el MOSFET de la tira.
// GPIO2, 8 y 9 son pines de strapping: nada que pueda estar a nivel bajo en el
// reset va en ellos (SDA/SCL llevan pull-up en placa).
#define PIN_LED_PWM 5   // antes STEP

#define PIN_SDA 8
#define PIN_SCL 9

// El encoder llega desplazado una posicion respecto al esquema (ver AstroK).
#define PIN_ENC_S1 1    // CLK
#define PIN_ENC_S2 3    // DT
#define PIN_ENC_SW 0

// PWM: 15,625 kHz, 10 bits (1024 niveles), como el FlatPanel con Nano: por
// encima de lo que ven ojo y camara y lo bastante lento para que el
// optoacoplador del modulo XY-MOS se mantenga en zona lineal.
//
// Con un panel electroluminiscente (PANEL_EL) el PWM no maneja una tira sino la
// alimentacion de 5 V del inversor del panel, que oscila a cientos de Hz o pocos
// kHz: 15,6 kHz puede interactuar con ese oscilador. Se parte de 1 kHz; ajustar
// con -D PWM_FREQ_HZ=... midiendo con la camara a exposiciones cortas.
#ifndef PWM_FREQ_HZ
  #ifdef PANEL_EL
    #define PWM_FREQ_HZ 1000
  #else
    #define PWM_FREQ_HZ 15625
  #endif
#endif
#define PWM_BITS 10
#define PWM_CHANNEL 0

// Tapa con servo. Jumper MODE1 puesto (LOW) = con tapa.
#define PIN_SERVO 6         // antes DIR
#define PIN_COVER_JUMPER 4

// Los canales LEDC 0 y 1 comparten timer (y el 0 es el panel): el servo va en el 2.
#define SERVO_CHANNEL 2
#define SERVO_FREQ_HZ 50
#define SERVO_BITS 14

#define SERVO_MIN_US 500
#define SERVO_MAX_US 2500
#define SERVO_SPEED_US_S 300    // rampa, en us de pulso por segundo
#define SERVO_SETTLE_MS 500     // tiempo con pulsos al llegar, antes de soltar el servo

#endif
