#include "avisos.h"
#include "config.h"
#include "actuadores.h"
#include "maquina_estados.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "led_strip.h"

static const char *TAG = "AVISOS";

// "Agua lista" se ve en el LED durante este tiempo
#define T_AGUA_LISTA_US   (10 * 1000000LL)
#define T_PARPADEO_US     500000LL
// En REPOSO, con el color quieto este tiempo, se libera el RMT para poder dormir
#define T_LIBERAR_US      (2 * 1000000LL)

static led_strip_handle_t led = NULL;
static uint32_t color_actual = 0xFFFFFFFF;
static int64_t t_color_us = 0;

// Pitidos pendientes: cada pulso es un tiempo encendido y otro apagado
static int pulsos_restantes = 0;
static int64_t duracion_pulso_us = 0;
static int64_t t_ultimo_us = 0;
static bool pitando = false;

static aviso_t aviso_led = AVISO_NINGUNO;
static int64_t t_aviso_led_us = 0;

static bool crear_led(void)
{
    if (led != NULL) return true;

    // El LED de IO14 es un WS2812: se maneja con el RMT, no con gpio_set_level
    led_strip_config_t cfg = {
        .strip_gpio_num = PIN_LED,
        .max_leds = 1,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
    };
    led_strip_rmt_config_t rmt = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
    };
    if (led_strip_new_rmt_device(&cfg, &rmt, &led) != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar el LED");
        led = NULL;
        return false;
    }
    return true;
}

// El canal RMT tiene tomado un bloqueo de energía y no deja entrar en light sleep.
// El WS2812 mantiene el último color sin refresco, así que se puede soltar
static void liberar_led(void)
{
    if (led == NULL) return;
    led_strip_del(led);
    led = NULL;
    gpio_set_direction(PIN_LED, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_LED, 0);
}

static void poner_color(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t c = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    if (c == color_actual || !crear_led()) return;

    if (led_strip_set_pixel(led, 0, r, g, b) == ESP_OK && led_strip_refresh(led) == ESP_OK) {
        color_actual = c;
        t_color_us = esp_timer_get_time();
    }
}

void avisos_init(void)
{
    poner_color(0, 0, 0);
    actuadores_buzzer(false);
}

void avisos_lanzar(aviso_t a)
{
    switch (a) {
    case AVISO_AGUA_LISTA:
        pulsos_restantes = 2;
        duracion_pulso_us = 200000;
        break;
    case AVISO_FILTRO_SATURADO:
        pulsos_restantes = 3;
        duracion_pulso_us = 400000;
        break;
    case AVISO_ERROR:
        pulsos_restantes = 5;
        duracion_pulso_us = 150000;
        break;
    default:
        pulsos_restantes = 0;
        break;
    }

    if (a == AVISO_AGUA_LISTA || a == AVISO_FILTRO_SATURADO) {
        aviso_led = a;
        t_aviso_led_us = esp_timer_get_time();
    }

    t_ultimo_us = esp_timer_get_time();
    pitando = pulsos_restantes > 0;
    actuadores_buzzer(pitando);
}

bool avisos_activos(void)
{
    return pulsos_restantes > 0;
}

static void actualizar_buzzer(int64_t ahora)
{
    if (pulsos_restantes <= 0 || ahora - t_ultimo_us < duracion_pulso_us) return;

    t_ultimo_us = ahora;
    if (pitando) {
        pitando = false;
        pulsos_restantes--;
    } else {
        pitando = true;
    }
    actuadores_buzzer(pitando);
}

static void actualizar_led(int64_t ahora)
{
    bool encendido = (ahora / T_PARPADEO_US) % 2 == 0;
    estado_t e = fsm_estado();

    if (aviso_led == AVISO_AGUA_LISTA && ahora - t_aviso_led_us > T_AGUA_LISTA_US) aviso_led = AVISO_NINGUNO;
    // El aviso de filtro se queda en REPOSO hasta la siguiente ducha
    if (aviso_led == AVISO_FILTRO_SATURADO && e != EST_REPOSO && e != EST_FILTRADO) aviso_led = AVISO_NINGUNO;

    if (e == EST_ERROR) {
        if (encendido) poner_color(60, 0, 0);
        else poner_color(0, 0, 0);
    } else if (aviso_led == AVISO_AGUA_LISTA) {
        if (encendido) poner_color(0, 60, 0);
        else poner_color(0, 0, 0);
    } else if (aviso_led == AVISO_FILTRO_SATURADO) {
        poner_color(60, 20, 0);
    } else if (e == EST_REPOSO) {
        poner_color(0, 8, 0);
    } else {
        poner_color(0, 0, 40);
    }

    if (e == EST_REPOSO && ahora - t_color_us > T_LIBERAR_US) liberar_led();
}

void avisos_update(void)
{
    int64_t ahora = esp_timer_get_time();
    actualizar_buzzer(ahora);
    actualizar_led(ahora);
}
