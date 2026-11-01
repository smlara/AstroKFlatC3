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

// PWM: 20 kHz, 10 bits (1024 niveles), por encima de lo que ven ojo y camara.
#define PWM_FREQ_HZ 20000
#define PWM_BITS 10
#define PWM_CHANNEL 0

#endif
