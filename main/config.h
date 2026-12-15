#pragma once
#include "driver/gpio.h"

// 1 = ESP32 DevKit + extensión (la bomba va en un relé de la extensión).
// 0 = Eduponics Mini (la bomba va en su relé de IO23)
#define PLACA_DEVKIT          1

// Eduponics Mini
#define PIN_RELE_BOMBA        GPIO_NUM_23   // solo con PLACA_DEVKIT 0: choca con PIN_LCD_MOSI
#define BOMBA_NIVEL_ON        1
#define PIN_NIVEL             GPIO_NUM_21
#define PIN_LED               GPIO_NUM_14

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
// Sin comprobar: si el toque sale en otro sitio, probar a cambiar estos tres
#define TACTIL_SWAP_XY        0
#define TACTIL_MIRROR_X       0
#define TACTIL_MIRROR_Y       0

// Placa de extensión
#define PIN_I2C_SDA           GPIO_NUM_32
#define PIN_I2C_SCL           GPIO_NUM_33
#define MCP_RELE_BOMBA        0     // relé 1 (GPA0), bomba del depósito con PLACA_DEVKIT
#define MCP_RELE_CALENTADOR   1     // relé 2 (GPA1), activa el módulo de 30 A
// Bomba de la bandeja al depósito 2, relé 3 (GPA2). 0 si la bandeja vacía por gravedad
#define USAR_BOMBA_BANDEJA    0
#define MCP_RELE_BANDEJA      2
#define MCP_BIT_BUZZER        4     // GPA4 (conector J11), activo en alto
// Relé Gravity DFR0017 de la válvula motorizada, en GPA5 (conector J11). Activo en alto
#define MCP_RELE_VALVULA      5
#define VALVULA_NIVEL_ON      1
// Tiempo que tarda la válvula en abrir. Provisional: cronometrarla
#define VALVULA_T_APERTURA_MS 8000
// Sin comprobar: probarlo con la placa antes de conectar el calentador
#define RELE_EXT_NIVEL_ON     1
// Sin comprobar: STEMinds enciende los MOSFET de los sensores con nivel alto
#define MOSFET_NIVEL_ON       1

#define PIN_ONEWIRE    GPIO_NUM_19
#define NIVEL_VALOR_CON_AGUA  1
// Para que el oleaje del agua no dispare un error de nivel
#define NIVEL_ANTIRREBOTE_MS  500

#define TEMP_OBJETIVO_DEFECTO 38.0f
#define TEMP_MIN_C            20.0f
#define TEMP_MAX_C            45.0f
#define TEMP_SEGURIDAD_C      55.0f
#define HISTERESIS_C          1.0f

#define TURBIDEZ_CANAL_ADS    0     // AIN0
#define TURBIDEZ_DIVISOR      1.0f  // sin divisor: el ADS mide a ±6,144 V
// Voltios del sensor, del datasheet. Hay que calibrarlo con el sensor real: con agua limpia da más tensión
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

#define AP_SSID               "ESP32_SBC26M14"
#define AP_CANAL              6
#define WIFI_MAX_REINTENTOS   10
