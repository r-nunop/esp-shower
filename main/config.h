#pragma once
#include "driver/gpio.h"

#define PIN_NIVEL             GPIO_NUM_21

// Pantalla TFT de 3,5" 320x480 por SPI: controlador ILI9488 y táctil resistiva XPT2046.
// Comparten SCK, MOSI y MISO; cada una tiene su CS. El SDO (MISO) de la pantalla no se conecta.
// Todo a 3,3 V
#define PANTALLA_SPI_HOST     SPI3_HOST      // VSPI: IO18 e IO23 son sus pines directos
#define PANTALLA_SPI_HZ       (20 * 1000 * 1000)
#define PANTALLA_ANCHO        320
#define PANTALLA_ALTO         480
#define PIN_LCD_SCLK          GPIO_NUM_18    // SCK  (y T_CLK)
#define PIN_LCD_MOSI          GPIO_NUM_23    // SDI  (y T_DIN)
#define PIN_TACTIL_MISO       GPIO_NUM_27    // T_DO
#define PIN_LCD_CS            GPIO_NUM_5     // CS
#define PIN_LCD_DC            GPIO_NUM_4     // DC/RS
#define PIN_LCD_RST           GPIO_NUM_22    // RESET
#define PIN_LCD_BL            GPIO_NUM_25    // LED. GPIO_NUM_NC si se conecta fijo a 3,3 V
#define LCD_BL_NIVEL_ON       1
#define PIN_TACTIL_CS         GPIO_NUM_26    // T_CS
#define PIN_TACTIL_IRQ        GPIO_NUM_13    // T_IRQ, baja al tocar
// Sin comprobar con la pantalla: si los colores salen invertidos o cambiados, tocar esto
#define PANTALLA_INVERTIR_COLOR false
// A 0: la calibración (ejes, sentido y escala) se hace en el callback process_coordinates de pantalla.c
#define TACTIL_SWAP_XY        0
#define TACTIL_MIRROR_X       0
#define TACTIL_MIRROR_Y       0
// Valores medidos el 20/12 tocando las esquinas; la x del táctil es la altura (invertida) y la y es el ancho
#define TACTIL_X_ARRIBA       290
#define TACTIL_X_ABAJO        22
#define TACTIL_Y_IZQ          60
#define TACTIL_Y_DER          420
// 1: saca por log las coordenadas de cada toque, antes y después de calibrar, para recalibrar el táctil
#define TACTIL_DEBUG          0

// Módulo de 4 relés de 5 V (SRD-05VDC-SL-C con optoacoplador), cada IN directo a un GPIO.
// Por qué estos pines:
// - GPIO32 y GPIO33 quedan libres al quitar el I2C de la placa de extensión.
// - GPIO16 y GPIO17 sirven en el módulo WROOM; en un WROVER los ocupa la PSRAM.
// - Ningún relé va en un pin de arranque (0, 2, 5, 12, 15). Al arrancar o tras un reinicio
//   los GPIO quedan sin nivel y, con disparo por nivel alto, los relés quedan apagados.
#define PIN_RELE_BOMBA        GPIO_NUM_32   // IN1, relé 1: bomba del depósito
#define PIN_RELE_CALENTADOR   GPIO_NUM_33   // IN2, relé 2: activa el módulo de relé de 10 A (SRD-12VDC-SL-C)
#define PIN_RELE_VALVULA      GPIO_NUM_16   // IN3, relé 3: válvula motorizada. Activado = abierta
// Relé 4: bomba de la bandeja al depósito 2. 0 si la bandeja vacía por gravedad
#define USAR_BOMBA_BANDEJA    0
#define PIN_RELE_BANDEJA      GPIO_NUM_17   // IN4
// Jumpers S1-S4 del módulo en «High»: cada relé se activa con nivel alto en su IN
#define RELE_NIVEL_ON         1
// Buzzer activo, directo al GPIO
#define PIN_BUZZER            GPIO_NUM_14
#define BUZZER_NIVEL_ON       1
// Tiempo que tarda la válvula en abrir. Provisional: cronometrarla
#define VALVULA_T_APERTURA_MS 8000

#define PIN_ONEWIRE    GPIO_NUM_19
#define NIVEL_VALOR_CON_AGUA  1
// Para que el oleaje del agua no dispare un error de nivel
#define NIVEL_ANTIRREBOTE_MS  500

#define TEMP_OBJETIVO_DEFECTO 38.0f
#define TEMP_MIN_C            20.0f
#define TEMP_MAX_C            45.0f
#define TEMP_SEGURIDAD_C      55.0f
#define HISTERESIS_C          1.0f
// Tiempo seguido sin lectura válida al calentar antes de dar error del sensor
#define TEMP_GRACIA_MS        5000

// Sensor de turbidez en GPIO34: es del ADC1 (el ADC2 lo comparte el Wi-Fi) y solo de entrada.
// Divisor 10k/10k porque el SEN0189 da hasta unos 4,5 V y el ADC con atenuación de 12 dB
// solo mide bien entre 150 y 2450 mV (documentación de ESP-IDF): 4,5 V / 2 = 2,25 V.
#define PIN_TURBIDEZ          GPIO_NUM_34
#define TURBIDEZ_FACTOR_DIVISOR 2.0f
// Voltios del sensor (antes del divisor), del datasheet. Hay que calibrarlo con el sensor real: con agua limpia da más tensión
#define TURBIDEZ_V_LIMPIA     4.2f
#define TURBIDEZ_V_TURBIA     2.5f
#define TURBIDEZ_MUESTRAS     8
#define UMBRAL_TURBIDEZ_PCT   60.0f

#define PERIODO_FSM_MS        100
#define PERIODO_REPOSO_MS     1000
#define CADENCIA_DEFECTO_MS   1000
#define CADENCIA_MAX_S        3600.0f
#define CADENCIA_REPOSO_MS    (60 * 1000)
#define TIMEOUT_LLENADO_MS    (120 * 1000)
// Con 120 W se tarda unos 15 min por litro
#define TIMEOUT_PRECALENT_MS  (25 * 60 * 1000)
#define DUCHA_MAX_MS          (600 * 1000)
#define FILTRADO_MS           (30 * 1000)

#define RPC_INICIAR           "iniciar"
#define RPC_DETENER           "detener"
#define RPC_SET_TEMP          "setTemperatura"
#define RPC_RESET             "reset"
#define RPC_SET_CADENCIA      "setCadencia"
#define RPC_OTA               "startOTA"
// Solo para la demo: en la maqueta el sensor de turbidez no llega a tocar el agua
#define RPC_SIM_TURBIDEZ      "simularTurbidez"
#define RPC_SIM_SOBRETEMP     "simularSobretemp"
// Temperatura que se finge al simular la sobretemperatura, tiene que pasar de TEMP_SEGURIDAD_C
#define SIM_TEMP_C            60.0f

#define AP_SSID               "ESP32_SBC26M14"
#define AP_CANAL              6
#define WIFI_MAX_REINTENTOS   10
