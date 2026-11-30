#ifndef CONFIG_H
#define CONFIG_H

// Pines de la placa AstroK (ESP32-C3 SuperMini). El TMC2209 no se monta, asi
// que STEP queda libre y se usa como salida PWM hacia el modulo XY-MOS.
// GPIO2, 8 y 9 son pines de strapping: nada que pueda estar a nivel bajo en el
// reset va en ellos (SDA/SCL llevan pull-up en placa).
#define PIN_LED_PWM 5   // antes STEP

#define PIN_SDA 8
#define PIN_SCL 9

// El encoder llega desplazado una posicion respecto al esquema (ver AstroK).
#define PIN_ENC_S1 1    // CLK
#define PIN_ENC_S2 3    // DT
#define PIN_ENC_SW 0

// PWM, 10 bits (1024 niveles), sobre la alimentacion de 5 V del inversor del
// panel electroluminiscente, que oscila a cientos de Hz o pocos kHz. Probado a
// 1 kHz; ajustar con -D PWM_FREQ_HZ=... midiendo con la camara a exposiciones
// cortas.
#ifndef PWM_FREQ_HZ
  #define PWM_FREQ_HZ 1000
#endif
#define PWM_BITS 10

// Variante para la actualizacion de firmware: va en el nombre del .bin
// (astrokpanel_<variante>_v<x.y.z>_<aaaammdd>.bin) y la app ofrece la suya.
// Solo hay una, EL (panel electroluminiscente).
#define FW_VARIANT "EL"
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

// Red (2.0). Valores de una placa con la NVS vacia; los cambia la app o la web.
// Nombre del AP por defecto y del anuncio BLE: prefijo + 6 hex de la MAC.
#define DEVICE_NAME_PREFIX "AstroKPanel_"
// false: ni radio ni servidores (Alpaca, web); solo USB y BLE. Arranca sin
// esperar al WiFi. Pulsar el encoder al arrancar levanta el AP igualmente.
#define DEFAULT_WIFI_ENABLED true
#define DEFAULT_WIFI_TIMEOUT_MS 1000
#define DEFAULT_WIFI_RETRIES 10
#define DEFAULT_WIFI_AP_PASSWORD "12345678"
// false: no se anuncia ni acepta conexiones por Bluetooth.
#define DEFAULT_BLE_ENABLED true

// Alpaca: API en 11111, descubrimiento UDP en 32227. El puerto 80 redirige al
// 11111, para poder escribir solo la IP en el navegador.
#define ALPACA_PORT 11111
#define ALPACA_DISCOVERY_PORT 32227

#endif
