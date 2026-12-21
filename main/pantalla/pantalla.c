#include "pantalla.h"
#include "config.h"
#include "maquina_estados.h"
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_ili9488.h"
#include "esp_lcd_touch_xpt2046.h"
#include "esp_lvgl_port.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "esp_log.h"

static const char *TAG = "PANTALLA";

// Líneas que dibuja LVGL de cada vez. El ESP32 no tiene PSRAM: no cabe la pantalla entera
#define LINEAS_BUFFER     20
#define PIXELES_BUFFER    (PANTALLA_ANCHO * LINEAS_BUFFER)

#define PASO_TEMP_C       0.5f
// Si se toca + o - y no se pulsa Aplicar, se vuelve al objetivo actual
#define T_EDICION_US      (15 * 1000000LL)
// En REPOSO se apaga la pantalla y se deja dormir al chip tras este tiempo sin tocarla
#define T_ACTIVA_US       (60 * 1000000LL)
// El toque que despierta la pantalla no cuenta como pulsación: si no, al soltar el dedo
// se pulsaba el botón que hubiera debajo (p. ej. Iniciar en la pantalla de inicio)
#define T_IGNORAR_TOQUE_US (1000 * 1000LL)
// Detener va con pulsación larga: el ruido del relé del calentador mete toques fantasma
// en la táctil y alguno paraba la ducha
#define T_PULSACION_LARGA_MS 1000

#define BARRA_MIN_C       0
#define BARRA_MAX_C       60

#define COLOR_FONDO       0x000000
#define COLOR_INICIO      0x0B2545
#define COLOR_ERROR       0x5C0A0A
#define COLOR_VERDE       0x2E9E44
#define COLOR_ROJO        0xC62828
#define COLOR_AZUL        0x1E63B5
#define COLOR_AMBAR       0xE0A100
#define COLOR_GRIS        0x5A5A5A

typedef enum { PANT_NINGUNA = -1, PANT_INICIO, PANT_DUCHA, PANT_ERROR } pant_t;

typedef enum {
    BTN_SUBIR,
    BTN_BAJAR,
    BTN_APLICAR,
    BTN_DETENER,
    BTN_INICIAR,
    BTN_RESET
} boton_t;

enum { LED_NIVEL_BAJO, LED_AGUA_LISTA, LED_CALENTANDO, LED_FILTRO, NUM_LEDS };

static bool lista = false;
static esp_pm_lock_handle_t sin_light_sleep = NULL;
static bool lock_tomado = false;
static bool encendida = true;
static volatile bool toque_dormida = false;
static estado_t ult_estado = EST_REPOSO;

// Compartido entre la tarea de LVGL (botones) y fsm_task
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static int64_t t_actividad_us = 0;
static int64_t t_encendido_us = 0;
static float t_obj_actual = TEMP_OBJETIVO_DEFECTO;
static bool editando = false;
static float t_editada = TEMP_OBJETIVO_DEFECTO;
static int64_t t_edicion_us = 0;

// Objetos de LVGL. Solo se tocan con lvgl_port_lock() tomado
static lv_obj_t *scr[3];
static lv_obj_t *lbl_mensaje, *lbl_temp, *barra_temp, *lbl_objetivo, *led_pendiente;
static lv_obj_t *btn_aplicar, *lbl_causa;
static lv_obj_t *led[NUM_LEDS];

// Último valor mostrado de cada cosa (-1 = sin mostrar)
static pant_t ult_pant = PANT_NINGUNA;
static int ult_msg, ult_temp, ult_obj, ult_pend, ult_err;
static int ult_led[NUM_LEDS];

static void olvidar_mostrados(void)
{
    ult_msg = ult_temp = ult_obj = ult_pend = ult_err = -1;
    for (int i = 0; i < NUM_LEDS; i++) ult_led[i] = -1;
}

static void marcar_actividad(void)
{
    int64_t ahora = esp_timer_get_time();
    portENTER_CRITICAL(&mux);
    t_actividad_us = ahora;
    portEXIT_CRITICAL(&mux);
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

// Se ejecuta en la tarea de LVGL al soltar un botón
static void al_pulsar(lv_event_t *ev)
{
    boton_t boton = (boton_t)(intptr_t)lv_event_get_user_data(ev);
    int64_t ahora = esp_timer_get_time();
    bool aplicar = false;
    float t_nueva = 0.0f;

    marcar_actividad();
    portENTER_CRITICAL(&mux);
    bool recien_encendida = ahora - t_encendido_us < T_IGNORAR_TOQUE_US;
    portEXIT_CRITICAL(&mux);
    if (recien_encendida) return;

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

// Construcción de las pantallas

static lv_obj_t *nueva_pantalla(uint32_t color)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s, lv_color_hex(color), 0);
    lv_obj_set_style_text_color(s, lv_color_white(), 0);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    return s;
}

static lv_obj_t *etiqueta(lv_obj_t *padre, const char *txt, const lv_font_t *fuente, lv_coord_t y)
{
    lv_obj_t *l = lv_label_create(padre);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, fuente, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

static lv_obj_t *boton(lv_obj_t *padre, const char *txt, const lv_font_t *fuente, uint32_t color,
                       lv_coord_t ancho, lv_coord_t alto, boton_t id)
{
    lv_obj_t *b = lv_button_create(padre);
    lv_obj_set_size(b, ancho, alto);
    lv_obj_set_style_bg_color(b, lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COLOR_GRIS), LV_STATE_DISABLED);
    lv_event_code_t evento = id == BTN_DETENER ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED;
    lv_obj_add_event_cb(b, al_pulsar, evento, (void *)(intptr_t)id);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, fuente, 0);
    lv_obj_center(l);
    return b;
}

static void crear_inicio(void)
{
    lv_obj_t *s = scr[PANT_INICIO] = nueva_pantalla(COLOR_INICIO);
    etiqueta(s, "S-PockShower", &lv_font_montserrat_28, 70);
    etiqueta(s, "Ducha portable", &lv_font_montserrat_20, 115);
    lv_obj_t *b = boton(s, "Iniciar ducha", &lv_font_montserrat_28, COLOR_VERDE, 260, 100, BTN_INICIAR);
    lv_obj_align(b, LV_ALIGN_CENTER, 0, 30);
    etiqueta(s, "Pulsa para empezar", &lv_font_montserrat_14, 380);
}

static void crear_ducha(void)
{
    lv_obj_t *s = scr[PANT_DUCHA] = nueva_pantalla(COLOR_FONDO);

    lbl_mensaje = etiqueta(s, "", &lv_font_montserrat_28, 8);

    etiqueta(s, "Temperatura actual", &lv_font_montserrat_20, 55);
    lbl_temp = etiqueta(s, "--.-", &lv_font_montserrat_48, 80);
    barra_temp = lv_bar_create(s);
    lv_obj_set_size(barra_temp, 280, 16);
    lv_obj_align(barra_temp, LV_ALIGN_TOP_MID, 0, 140);
    lv_bar_set_range(barra_temp, BARRA_MIN_C, BARRA_MAX_C);
    lv_obj_set_style_bg_color(barra_temp, lv_color_hex(COLOR_ROJO), LV_PART_INDICATOR);

    static const char *nombres[NUM_LEDS] = { "Nivel bajo", "Agua lista", "Calentando", "Filtro" };
    static const uint32_t colores[NUM_LEDS] = { COLOR_AZUL, COLOR_VERDE, COLOR_AMBAR, COLOR_ROJO };
    for (int i = 0; i < NUM_LEDS; i++) {
        lv_coord_t x = (lv_coord_t)(-120 + i * 80);
        led[i] = lv_led_create(s);
        lv_obj_set_size(led[i], 22, 22);
        lv_led_set_color(led[i], lv_color_hex(colores[i]));
        lv_led_off(led[i]);
        lv_obj_align(led[i], LV_ALIGN_TOP_MID, x, 172);
        lv_obj_t *l = etiqueta(s, nombres[i], &lv_font_montserrat_14, 200);
        lv_obj_align(l, LV_ALIGN_TOP_MID, x, 200);
    }

    etiqueta(s, "Ajustar temperatura", &lv_font_montserrat_20, 235);
    lv_obj_t *b = boton(s, "-", &lv_font_montserrat_48, COLOR_AZUL, 70, 70, BTN_BAJAR);
    lv_obj_align(b, LV_ALIGN_TOP_LEFT, 10, 265);
    b = boton(s, "+", &lv_font_montserrat_48, COLOR_AZUL, 70, 70, BTN_SUBIR);
    lv_obj_align(b, LV_ALIGN_TOP_RIGHT, -10, 265);
    lbl_objetivo = etiqueta(s, "--.-", &lv_font_montserrat_48, 275);

    btn_aplicar = boton(s, "Aplicar", &lv_font_montserrat_28, COLOR_VERDE, 220, 56, BTN_APLICAR);
    lv_obj_align(btn_aplicar, LV_ALIGN_TOP_MID, -15, 348);
    // LED pequeño junto a Aplicar: encendido mientras hay un cambio sin aplicar
    led_pendiente = lv_led_create(s);
    lv_obj_set_size(led_pendiente, 14, 14);
    lv_led_set_color(led_pendiente, lv_color_hex(COLOR_VERDE));
    lv_led_off(led_pendiente);
    lv_obj_align(led_pendiente, LV_ALIGN_TOP_MID, 115, 369);

    b = boton(s, "Parar (mantener)", &lv_font_montserrat_28, COLOR_ROJO, 300, 56, BTN_DETENER);
    lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 414);
}

static void crear_error(void)
{
    lv_obj_t *s = scr[PANT_ERROR] = nueva_pantalla(COLOR_ERROR);
    etiqueta(s, "ERROR", &lv_font_montserrat_48, 60);
    etiqueta(s, "Ducha bloqueada", &lv_font_montserrat_20, 125);
    lbl_causa = etiqueta(s, "", &lv_font_montserrat_20, 175);
    lv_obj_set_width(lbl_causa, 280);
    lv_label_set_long_mode(lbl_causa, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(lbl_causa, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *b = boton(s, "Reiniciar", &lv_font_montserrat_28, COLOR_ROJO, 240, 80, BTN_RESET);
    lv_obj_set_style_border_color(b, lv_color_white(), 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 300);
}

// Encendido, apagado y light sleep

static void retroiluminacion(bool on)
{
    if (PIN_LCD_BL != GPIO_NUM_NC) gpio_set_level(PIN_LCD_BL, on ? LCD_BL_NIVEL_ON : !LCD_BL_NIVEL_ON);
}

// Mientras se usa la pantalla no se deja entrar en light sleep
static void permitir_dormir(bool permitir)
{
    if (sin_light_sleep == NULL || permitir != lock_tomado) return;
    if (permitir) esp_pm_lock_release(sin_light_sleep);
    else esp_pm_lock_acquire(sin_light_sleep);
    lock_tomado = !permitir;
}

// T_IRQ de la táctil baja al tocar. Solo se usa con la pantalla apagada:
// encendida, la propia lectura de la táctil también lo baja
static void IRAM_ATTR isr_toque(void *arg)
{
    toque_dormida = true;
    gpio_intr_disable(PIN_TACTIL_IRQ);
}

static void apagar(void)
{
    if (!encendida) return;
    encendida = false;
    retroiluminacion(false);
    lvgl_port_stop();
    toque_dormida = false;
    gpio_intr_enable(PIN_TACTIL_IRQ);
    permitir_dormir(true);
}

static void encender(void)
{
    toque_dormida = false;
    if (encendida) return;
    gpio_intr_disable(PIN_TACTIL_IRQ);
    permitir_dormir(false);
    lvgl_port_resume();
    retroiluminacion(true);
    encendida = true;
    portENTER_CRITICAL(&mux);
    t_encendido_us = esp_timer_get_time();
    portEXIT_CRITICAL(&mux);
    marcar_actividad();
}

// Inicialización

// Se llama con cada toque, antes de aplicar swap_xy y mirror_x/y (que están a 0).
// Pasa las coordenadas del táctil a las de la pantalla en vertical con los valores medidos
// en config.h: la x del táctil da la altura (invertida) y la y da el ancho.
static void procesar_toque(esp_lcd_touch_handle_t tp, uint16_t *x, uint16_t *y,
                           uint16_t *strength, uint8_t *point_num, uint8_t max_point_num)
{
    for (int i = 0; i < *point_num; i++) {
        int32_t px = ((int32_t)y[i] - TACTIL_Y_IZQ) * (PANTALLA_ANCHO - 1) / (TACTIL_Y_DER - TACTIL_Y_IZQ);
        int32_t py = (TACTIL_X_ARRIBA - (int32_t)x[i]) * (PANTALLA_ALTO - 1) / (TACTIL_X_ARRIBA - TACTIL_X_ABAJO);
        if (px < 0) px = 0;
        if (px > PANTALLA_ANCHO - 1) px = PANTALLA_ANCHO - 1;
        if (py < 0) py = 0;
        if (py > PANTALLA_ALTO - 1) py = PANTALLA_ALTO - 1;
#if TACTIL_DEBUG
        ESP_LOGI(TAG, "TACTIL x=%d y=%d -> x=%d y=%d", x[i], y[i], (int)px, (int)py);
#endif
        x[i] = (uint16_t)px;
        y[i] = (uint16_t)py;
    }
}

static esp_err_t iniciar_hardware(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel,
                                  esp_lcd_touch_handle_t *tactil)
{
    if (PIN_LCD_BL != GPIO_NUM_NC) {
        gpio_config_t bl = { .pin_bit_mask = 1ULL << PIN_LCD_BL, .mode = GPIO_MODE_OUTPUT };
        gpio_config(&bl);
        retroiluminacion(false);
    }

    // Bus compartido por la pantalla y la táctil. El SDO (MISO) de la pantalla no se conecta
    spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCLK,
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = PIN_TACTIL_MISO,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = PIXELES_BUFFER * 3,
    };
    esp_err_t ret = spi_bus_initialize(PANTALLA_SPI_HOST, &bus, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) return ret;

    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = PIN_LCD_CS,
        .dc_gpio_num = PIN_LCD_DC,
        .spi_mode = 0,
        .pclk_hz = PANTALLA_SPI_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ret = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)PANTALLA_SPI_HOST, &io_cfg, io);
    if (ret != ESP_OK) return ret;

    // Por SPI el ILI9488 solo admite color de 18 bits: el driver convierte desde 16 bits
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 18,
    };
    ret = esp_lcd_new_panel_ili9488(*io, &panel_cfg, PIXELES_BUFFER, panel);
    if (ret != ESP_OK) return ret;
    esp_lcd_panel_reset(*panel);
    esp_lcd_panel_init(*panel);
    esp_lcd_panel_invert_color(*panel, PANTALLA_INVERTIR_COLOR);
    esp_lcd_panel_disp_on_off(*panel, true);

    esp_lcd_panel_io_handle_t tp_io = NULL;
    esp_lcd_panel_io_spi_config_t tp_io_cfg = ESP_LCD_TOUCH_IO_SPI_XPT2046_CONFIG(PIN_TACTIL_CS);
    ret = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)PANTALLA_SPI_HOST, &tp_io_cfg, &tp_io);
    if (ret != ESP_OK) return ret;

    esp_lcd_touch_config_t tp_cfg = {
        .x_max = PANTALLA_ANCHO,
        .y_max = PANTALLA_ALTO,
        .rst_gpio_num = GPIO_NUM_NC,
        .int_gpio_num = GPIO_NUM_NC,
        .flags = {
            .swap_xy = TACTIL_SWAP_XY,
            .mirror_x = TACTIL_MIRROR_X,
            .mirror_y = TACTIL_MIRROR_Y,
        },
        .process_coordinates = procesar_toque,
    };
    return esp_lcd_touch_new_spi_xpt2046(tp_io, &tp_cfg, tactil);
}

void pantalla_init(void)
{
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_touch_handle_t tactil = NULL;

    esp_err_t ret = iniciar_hardware(&io, &panel, &tactil);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar la pantalla (%s)", esp_err_to_name(ret));
        return;
    }

    const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    if (lvgl_port_init(&lvgl_cfg) != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar LVGL");
        return;
    }

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io,
        .panel_handle = panel,
        .buffer_size = PIXELES_BUFFER,
        .double_buffer = false,
        .hres = PANTALLA_ANCHO,
        .vres = PANTALLA_ALTO,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = {
            .buff_dma = true,
            // El driver del ILI9488 espera los colores sin intercambiar bytes
            .swap_bytes = false,
        },
    };
    lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);
    if (disp == NULL) {
        ESP_LOGE(TAG, "No se pudo añadir la pantalla a LVGL");
        return;
    }
    const lvgl_port_touch_cfg_t touch_cfg = { .disp = disp, .handle = tactil };
    lv_indev_t *indev = lvgl_port_add_touch(&touch_cfg);
    if (indev == NULL) ESP_LOGW(TAG, "Sin táctil");
    else lv_indev_set_long_press_time(indev, T_PULSACION_LARGA_MS);

    if (lvgl_port_lock(0)) {
        crear_inicio();
        crear_ducha();
        crear_error();
        lvgl_port_unlock();
    }

    // Despertar con un toque cuando la pantalla está apagada
    gpio_config_t irq = {
        .pin_bit_mask = 1ULL << PIN_TACTIL_IRQ,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_LOW_LEVEL,
    };
    gpio_config(&irq);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_TACTIL_IRQ, isr_toque, NULL);
    gpio_intr_disable(PIN_TACTIL_IRQ);
    gpio_wakeup_enable(PIN_TACTIL_IRQ, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();

#ifdef CONFIG_PM_ENABLE
    esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "pantalla", &sin_light_sleep);
#endif
    permitir_dormir(false);
    retroiluminacion(true);
    olvidar_mostrados();
    marcar_actividad();
    lista = true;
}

// Actualización (desde fsm_task)

static pant_t pantalla_de(estado_t e)
{
    if (e == EST_REPOSO) return PANT_INICIO;
    if (e == EST_ERROR) return PANT_ERROR;
    return PANT_DUCHA;
}

static const char *mensaje_de(estado_t e, uint32_t *color)
{
    switch (e) {
    case EST_LLENADO:          *color = COLOR_AZUL;  return "LLENAR DEPOSITO";
    case EST_PRECALENTAMIENTO: *color = COLOR_AMBAR; return "CALENTANDO";
    case EST_FILTRADO:         *color = COLOR_AZUL;  return "FILTRANDO";
    default:                   *color = COLOR_VERDE; return "DUCHA LISTA";
    }
}

static const char *causa_de(codigo_error_t err)
{
    switch (err) {
    case ERR_TIMEOUT_LLENADO:   return "El deposito no se ha llenado a tiempo";
    case ERR_TIMEOUT_PRECALENT: return "El agua no ha llegado a la temperatura";
    case ERR_NIVEL_BAJO:        return "Falta agua en el deposito";
    case ERR_SOBRETEMP:         return "Agua demasiado caliente";
    case ERR_SENSOR_TEMP:       return "Fallo del sensor de temperatura";
    case ERR_ACTUADORES:        return "Fallo de los reles";
    default:                    return "";
    }
}

// 385 -> "38.5°C"
static void texto_temp(char *buf, size_t n, int decimas)
{
    snprintf(buf, n, "%.1f\xC2\xB0" "C", decimas / 10.0f);
}

static void poner_led(int i, bool on)
{
    if (ult_led[i] == on) return;
    ult_led[i] = on;
    if (on) lv_led_on(led[i]);
    else lv_led_off(led[i]);
}

void pantalla_actualizar(estado_t e, const lecturas_t *l, float t_obj, codigo_error_t err,
                         bool calentando, bool filtro_saturado)
{
    if (!lista) return;

    int64_t ahora = esp_timer_get_time();
    // Un cambio de estado cuenta como actividad: al volver a REPOSO la pantalla se queda
    // encendida T_ACTIVA_US en vez de apagarse de golpe
    if (e != ult_estado) {
        ult_estado = e;
        marcar_actividad();
    }
    portENTER_CRITICAL(&mux);
    t_obj_actual = t_obj;
    if (editando && ahora - t_edicion_us > T_EDICION_US) editando = false;
    float t_mostrar = editando ? t_editada : t_obj;
    bool pendiente = editando && t_editada != t_obj;
    int64_t t_act = t_actividad_us;
    portEXIT_CRITICAL(&mux);

    // La pantalla solo se apaga en REPOSO; un toque o un cambio de estado la enciende
    if (toque_dormida || e != EST_REPOSO) encender();
    else if (encendida && ahora - t_act > T_ACTIVA_US) apagar();
    if (!encendida) return;

    if (!lvgl_port_lock(50)) return;

    pant_t p = pantalla_de(e);
    if (p != ult_pant) {
        ult_pant = p;
        olvidar_mostrados();
        lv_screen_load(scr[p]);
    }

    char buf[24];
    if (p == PANT_ERROR) {
        if (ult_err != (int)err) {
            ult_err = err;
            lv_label_set_text(lbl_causa, causa_de(err));
        }
    } else if (p == PANT_DUCHA) {
        if (ult_msg != (int)e) {
            uint32_t color;
            ult_msg = e;
            lv_label_set_text(lbl_mensaje, mensaje_de(e, &color));
            lv_obj_set_style_text_color(lbl_mensaje, lv_color_hex(color), 0);
        }

        int temp = l->temp_valida ? (int)lroundf(l->temp_c * 10.0f) : INT32_MIN;
        if (ult_temp != temp) {
            ult_temp = temp;
            if (l->temp_valida) {
                texto_temp(buf, sizeof(buf), temp);
                lv_label_set_text(lbl_temp, buf);
                lv_bar_set_value(barra_temp, (int32_t)lroundf(l->temp_c), LV_ANIM_OFF);
            } else {
                lv_label_set_text(lbl_temp, "--.-");
                lv_bar_set_value(barra_temp, BARRA_MIN_C, LV_ANIM_OFF);
            }
        }

        int obj = (int)lroundf(t_mostrar * 10.0f);
        if (ult_obj != obj) {
            ult_obj = obj;
            texto_temp(buf, sizeof(buf), obj);
            lv_label_set_text(lbl_objetivo, buf);
        }

        if (ult_pend != pendiente) {
            ult_pend = pendiente;
            if (pendiente) {
                lv_led_on(led_pendiente);
                lv_obj_remove_state(btn_aplicar, LV_STATE_DISABLED);
            } else {
                lv_led_off(led_pendiente);
                lv_obj_add_state(btn_aplicar, LV_STATE_DISABLED);
            }
        }

        bool agua_lista = l->temp_valida && l->temp_c >= t_obj - HISTERESIS_C;
        poner_led(LED_NIVEL_BAJO, !l->nivel_ok);
        poner_led(LED_AGUA_LISTA, agua_lista);
        poner_led(LED_CALENTANDO, calentando);
        poner_led(LED_FILTRO, filtro_saturado);
    }

    lvgl_port_unlock();
}
