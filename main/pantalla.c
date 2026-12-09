#include "pantalla.h"
#include "config.h"
#include "maquina_estados.h"
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "esp_log.h"

static const char *TAG = "PANTALLA";

#define UART_PANTALLA     UART_NUM_2
#define TAM_BUF_RX        256
#define TAM_BUF_TX        256

// Códigos de ViSi-Genie (geniePi.h de 4D Systems)
#define GENIE_WRITE_OBJ     0x01
#define GENIE_REPORT_EVENT  0x07
#define OBJ_WINBUTTON       6
#define OBJ_FORM            10
#define OBJ_LEDDIGITS       15
#define OBJ_STRINGS         17
#define OBJ_THERMOMETER     18
#define OBJ_USERLED         19

// Objetos de utils/visi_genie_graphics/SPockShower_Screen.4DGenie
#define FORM_DUCHA        0
#define FORM_INICIO       1
#define FORM_ERROR        2

#define BTN_SUBIR         0
#define BTN_BAJAR         1
#define BTN_APLICAR       2
#define BTN_DETENER       3
#define BTN_INICIAR       4
#define BTN_RESET         5

#define LED_NIVEL_BAJO    0
#define LED_AGUA_LISTA    1
#define LED_CALENTANDO    2
#define LED_FILTRO        3
// LED pequeño junto a Aplicar: encendido mientras hay un cambio sin aplicar
#define LED_PENDIENTE     4

// Mensajes de estado de la pantalla de ducha: ocupan el mismo sitio
#define STR_OK            0
#define STR_CALENTANDO    1
#define STR_LLENAR        2
#define STR_FILTRO        3
#define STR_ETQ_ACTUAL    4
#define STR_ETQ_AJUSTAR   5
#define STR_TITULO        6
#define STR_ERROR         7
#define STR_SUBTITULO     8
#define STR_PISTA         9
#define STR_DETENIDA      10

#define DIG_OBJETIVO      0
#define TERMOMETRO        0
// Mínimo de la escala del termómetro en Workshop4. Comprobar con GTX que
// enviar 48 marca 38 °C; si marca 48, poner esto a 0
#define TERMO_MIN_C       (-10)
#define TERMO_MAX_C       85

#define PASO_TEMP_C       0.5f
// Si se toca ⬆/⬇ y no se pulsa Aplicar, se vuelve al objetivo actual
#define T_EDICION_US      (15 * 1000000LL)
// En REPOSO se deja dormir al chip tras este tiempo sin tocar la pantalla
#define T_ACTIVA_US       (60 * 1000000LL)
// Cada cierto tiempo se reenvía todo, por si la pantalla se ha reiniciado
#define T_REENVIO_US      (10 * 1000000LL)
#define T_REBOTE_US       300000LL

static QueueHandle_t cola_uart = NULL;
static esp_pm_lock_handle_t sin_light_sleep = NULL;
static bool lock_tomado = false;
static bool lista = false;

// Compartido entre la tarea de recepción y fsm_task
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static int64_t t_actividad_us = 0;
static float t_obj_actual = TEMP_OBJETIVO_DEFECTO;
static bool editando = false;
static float t_editada = TEMP_OBJETIVO_DEFECTO;
static int64_t t_edicion_us = 0;

// Último valor enviado de cada objeto (-1 = sin enviar)
static int ult_form, ult_msg, ult_termo, ult_obj;
static int ult_led[5];
static int64_t t_reenvio_us = 0;

static void olvidar_enviados(void)
{
    ult_form = ult_msg = ult_termo = ult_obj = -1;
    for (int i = 0; i < 5; i++) ult_led[i] = -1;
}

static void marcar_actividad(void)
{
    int64_t ahora = esp_timer_get_time();
    portENTER_CRITICAL(&mux);
    t_actividad_us = ahora;
    portEXIT_CRITICAL(&mux);
}

static void escribir_obj(uint8_t tipo, uint8_t indice, uint16_t valor)
{
    uint8_t m[6] = { GENIE_WRITE_OBJ, tipo, indice, valor >> 8, valor & 0xFF, 0 };
    for (int i = 0; i < 5; i++) m[5] ^= m[i];
    // Con buffer de TX solo copia los bytes y vuelve: no espera al ACK
    uart_write_bytes(UART_PANTALLA, m, sizeof(m));
}

static void enviar_si_cambia(int *ultimo, int valor, uint8_t tipo, uint8_t indice)
{
    if (*ultimo == valor) return;
    *ultimo = valor;
    escribir_obj(tipo, indice, (uint16_t)valor);
}

static void enviar_comando(cmd_tipo_t tipo, float valor)
{
    comando_t c = { .tipo = tipo, .valor = valor };
    if (!fsm_enviar_comando(&c)) ESP_LOGW(TAG, "Cola de comandos llena");
}

static float limitar(float t)
{
    if (t < TEMP_MIN_C) return TEMP_MIN_C;
    if (t > TEMP_MAX_C) return TEMP_MAX_C;
    return t;
}

static void procesar_evento(const uint8_t *m)
{
    static int ultimo_boton = -1;
    static int64_t t_ultimo_us = 0;

    if (m[1] != OBJ_WINBUTTON) return;

    int boton = m[2];
    int64_t ahora = esp_timer_get_time();
    if (boton == ultimo_boton && ahora - t_ultimo_us < T_REBOTE_US) return;
    ultimo_boton = boton;
    t_ultimo_us = ahora;

    bool aplicar = false;
    float t_nueva = 0.0f;

    portENTER_CRITICAL(&mux);
    float base = editando ? t_editada : t_obj_actual;
    switch (boton) {
    case BTN_SUBIR:
    case BTN_BAJAR:
        t_editada = limitar(base + (boton == BTN_SUBIR ? PASO_TEMP_C : -PASO_TEMP_C));
        editando = true;
        t_edicion_us = ahora;
        break;
    case BTN_APLICAR:
        if (editando) {
            aplicar = true;
            t_nueva = t_editada;
        }
        editando = false;
        break;
    default:
        break;
    }
    portEXIT_CRITICAL(&mux);

    switch (boton) {
    case BTN_APLICAR: if (aplicar) enviar_comando(CMD_SET_TEMP, t_nueva); break;
    case BTN_DETENER: enviar_comando(CMD_DETENER, 0.0f); break;
    case BTN_INICIAR: enviar_comando(CMD_INICIAR, 0.0f); break;
    case BTN_RESET:   enviar_comando(CMD_RESET, 0.0f); break;
    default: break;
    }
}

static void recepcion_task(void *arg)
{
    uint8_t m[6];
    int n = 0;
    uart_event_t ev;
    uint8_t buf[64];

    for (;;) {
        if (xQueueReceive(cola_uart, &ev, portMAX_DELAY) != pdTRUE) continue;
        marcar_actividad();

        if (ev.type == UART_FIFO_OVF || ev.type == UART_BUFFER_FULL) {
            uart_flush_input(UART_PANTALLA);
            xQueueReset(cola_uart);
            n = 0;
            continue;
        }
        if (ev.type != UART_DATA) {
            n = 0;
            continue;
        }

        int len;
        while ((len = uart_read_bytes(UART_PANTALLA, buf, sizeof(buf), 0)) > 0) {
            for (int i = 0; i < len; i++) {
                // Lo que no empieza por 0x07 (ACK 0x06, NAK 0x15...) se ignora
                if (n == 0 && buf[i] != GENIE_REPORT_EVENT) continue;
                m[n++] = buf[i];
                if (n < 6) continue;
                n = 0;

                uint8_t cs = 0;
                for (int j = 0; j < 5; j++) cs ^= m[j];
                if (cs == m[5]) procesar_evento(m);
                else ESP_LOGW(TAG, "Checksum incorrecto");
            }
        }
    }
}

// Mientras se usa la pantalla no se deja entrar en light sleep: la UART no recibe dormida
static void permitir_dormir(bool permitir)
{
    if (sin_light_sleep == NULL || permitir != lock_tomado) return;
    if (permitir) esp_pm_lock_release(sin_light_sleep);
    else esp_pm_lock_acquire(sin_light_sleep);
    lock_tomado = !permitir;
}

static int form_de(estado_t e)
{
    if (e == EST_REPOSO) return FORM_INICIO;
    if (e == EST_ERROR) return FORM_ERROR;
    return FORM_DUCHA;
}

static int mensaje_de(estado_t e)
{
    switch (e) {
    case EST_LLENADO:          return STR_LLENAR;
    case EST_PRECALENTAMIENTO: return STR_CALENTANDO;
    case EST_FILTRADO:         return STR_FILTRO;
    default:                   return STR_OK;
    }
}

// Al cambiar de pantalla se dibujan sus textos fijos y se reenvía todo lo demás
static void cambiar_form(int form)
{
    if (ult_form == form) return;
    olvidar_enviados();
    ult_form = form;
    escribir_obj(OBJ_FORM, form, 0);
    if (form == FORM_DUCHA) {
        escribir_obj(OBJ_STRINGS, STR_ETQ_ACTUAL, 0);
        escribir_obj(OBJ_STRINGS, STR_ETQ_AJUSTAR, 0);
    } else if (form == FORM_INICIO) {
        escribir_obj(OBJ_STRINGS, STR_TITULO, 0);
        escribir_obj(OBJ_STRINGS, STR_SUBTITULO, 0);
        escribir_obj(OBJ_STRINGS, STR_PISTA, 0);
    } else {
        escribir_obj(OBJ_STRINGS, STR_ERROR, 0);
        escribir_obj(OBJ_STRINGS, STR_DETENIDA, 0);
    }
}

void pantalla_init(void)
{
    uart_config_t cfg = {
        .baud_rate = PANTALLA_BAUDIOS,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        // REF_TICK no cambia con la frecuencia dinámica, así los baudios no varían
        .source_clk = UART_SCLK_REF_TICK,
    };
    if (uart_driver_install(UART_PANTALLA, TAM_BUF_RX, TAM_BUF_TX, 10, &cola_uart, 0) != ESP_OK ||
        uart_param_config(UART_PANTALLA, &cfg) != ESP_OK ||
        uart_set_pin(UART_PANTALLA, PIN_PANTALLA_TX, PIN_PANTALLA_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo configurar la UART");
        return;
    }

#ifdef CONFIG_PM_ENABLE
    esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "pantalla", &sin_light_sleep);
#endif
    // Dormido, un toque despierta al chip: la línea RX baja con el bit de start.
    // Ese primer mensaje se pierde
    gpio_wakeup_enable(PIN_PANTALLA_RX, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    olvidar_enviados();
    marcar_actividad();
    permitir_dormir(false);

    if (xTaskCreate(recepcion_task, "pantalla_rx", 4096, NULL, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "No se pudo crear la tarea de recepción");
        return;
    }
    lista = true;
}

void pantalla_actualizar(estado_t e, const lecturas_t *l, float t_obj, codigo_error_t err,
                         bool calentando, bool filtro_saturado)
{
    (void)err;
    if (!lista) return;

    int64_t ahora = esp_timer_get_time();
    portENTER_CRITICAL(&mux);
    t_obj_actual = t_obj;
    if (editando && ahora - t_edicion_us > T_EDICION_US) editando = false;
    float t_mostrar = editando ? t_editada : t_obj;
    bool pendiente = editando && t_editada != t_obj;
    int64_t t_act = t_actividad_us;
    portEXIT_CRITICAL(&mux);

    permitir_dormir(e == EST_REPOSO && ahora - t_act > T_ACTIVA_US);

    if (ahora - t_reenvio_us > T_REENVIO_US) {
        t_reenvio_us = ahora;
        olvidar_enviados();
    }

    cambiar_form(form_de(e));
    if (ult_form != FORM_DUCHA) return;

    int termo = 0;
    if (l->temp_valida) {
        int t = (int)lroundf(l->temp_c);
        if (t < TERMO_MIN_C) t = TERMO_MIN_C;
        if (t > TERMO_MAX_C) t = TERMO_MAX_C;
        termo = t - TERMO_MIN_C;
    }
    bool agua_lista = l->temp_valida && l->temp_c >= t_obj - HISTERESIS_C;

    int msg = mensaje_de(e);
    if (ult_msg != msg) {
        ult_msg = msg;
        escribir_obj(OBJ_STRINGS, msg, 0);
    }
    enviar_si_cambia(&ult_termo, termo, OBJ_THERMOMETER, TERMOMETRO);
    // 3 dígitos con 1 decimal: 38.5 °C se envía como 385
    enviar_si_cambia(&ult_obj, (int)lroundf(t_mostrar * 10.0f), OBJ_LEDDIGITS, DIG_OBJETIVO);
    enviar_si_cambia(&ult_led[LED_NIVEL_BAJO], !l->nivel_ok, OBJ_USERLED, LED_NIVEL_BAJO);
    enviar_si_cambia(&ult_led[LED_AGUA_LISTA], agua_lista, OBJ_USERLED, LED_AGUA_LISTA);
    enviar_si_cambia(&ult_led[LED_CALENTANDO], calentando, OBJ_USERLED, LED_CALENTANDO);
    enviar_si_cambia(&ult_led[LED_FILTRO], filtro_saturado, OBJ_USERLED, LED_FILTRO);
    enviar_si_cambia(&ult_led[LED_PENDIENTE], pendiente, OBJ_USERLED, LED_PENDIENTE);
}
