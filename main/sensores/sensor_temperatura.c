#include "sensor_temperatura.h"
#include "config.h"
#include <inttypes.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "onewire_bus.h"
#include "ds18b20.h"

static const char *TAG = "SENSOR_TEMP";

#define PERIODO_MS          250
#define ESPERA_FALLO_MS     500
#define PERIODO_REPOSO_US   (60 * 1000000LL)
#define CADUCIDAD_US        (3 * 1000000LL)
#define CADUCIDAD_REPOSO_US (2 * PERIODO_REPOSO_US)
#define TEMP_MIN_VALIDA_C   (-10.0f)
#define TEMP_MAX_VALIDA_C   100.0f

static onewire_bus_handle_t bus = NULL;
static ds18b20_device_handle_t sensor = NULL;
static volatile bool reposo = true;

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static float temp_c = 0.0f;
static bool valida = false;
static int64_t t_lectura_us = 0;

static bool crear_bus(void)
{
    if (bus != NULL) return true;

    onewire_bus_config_t cfg = { .bus_gpio_num = PIN_ONEWIRE };
    onewire_bus_rmt_config_t rmt = { .max_rx_bytes = 10 };
    esp_err_t ret = onewire_new_bus_rmt(&cfg, &rmt, &bus);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar el bus 1-Wire (%s)", esp_err_to_name(ret));
        bus = NULL;
        return false;
    }
    return true;
}

// El bus 1-Wire usa dos canales RMT, y cada canal activo tiene tomado un bloqueo de
// energía que impide el light sleep. Por eso en REPOSO se crea solo para medir
static void soltar_bus(void)
{
    if (sensor != NULL) ds18b20_del_device(sensor);
    if (bus != NULL) onewire_bus_del(bus);
    sensor = NULL;
    bus = NULL;
}

static bool buscar_sensor(void)
{
    onewire_device_iter_handle_t iter = NULL;
    if (onewire_new_device_iter(bus, &iter) != ESP_OK) return false;

    onewire_device_t dev;
    esp_err_t ret;
    do {
        ret = onewire_device_iter_get_next(iter, &dev);
        ds18b20_config_t cfg = {};
        if (ret == ESP_OK && ds18b20_new_device_from_enumeration(&dev, &cfg, &sensor) == ESP_OK) {
            ds18b20_set_resolution(sensor, DS18B20_RESOLUTION_12B);
            ESP_LOGI(TAG, "DS18B20 encontrado (ROM %016" PRIx64 ")", dev.address);
            break;
        }
    } while (ret != ESP_ERR_NOT_FOUND);

    onewire_del_device_iter(iter);
    return sensor != NULL;
}

static bool leer(float *t)
{
    esp_err_t ret = ds18b20_trigger_temperature_conversion(sensor);
    if (ret == ESP_OK) ret = ds18b20_get_temperature(sensor, t);
    if (ret != ESP_OK) ESP_LOGW(TAG, "Fallo al leer (%s)", esp_err_to_name(ret));
    return ret == ESP_OK;
}

static void guardar(float t)
{
    portENTER_CRITICAL(&mux);
    temp_c = t;
    valida = true;
    t_lectura_us = esp_timer_get_time();
    portEXIT_CRITICAL(&mux);
}

// Tras crear el bus, la primera lectura puede ser el 85 °C de reinicio del sensor
static bool medir(bool *descartar_85)
{
    float t = 0.0f;
    if (!leer(&t)) {
        *descartar_85 = true;
        return false;
    }
    if ((*descartar_85 && fabsf(t - 85.0f) < 0.01f) || isnan(t) ||
        t < TEMP_MIN_VALIDA_C || t > TEMP_MAX_VALIDA_C) {
        ESP_LOGW(TAG, "Lectura descartada: %.2f C", t);
        return false;
    }
    *descartar_85 = false;
    guardar(t);
    ESP_LOGI(TAG, "Temperatura: %.2f C", t);
    return true;
}

static void temp_task(void *arg)
{
    bool descartar_85 = true;
    int64_t t_reposo_us = 0;

    for (;;) {
        bool en_reposo = reposo;
        if (en_reposo && t_reposo_us != 0) {
            soltar_bus();
            if (esp_timer_get_time() - t_reposo_us < PERIODO_REPOSO_US) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
        }
        if (!crear_bus()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        if (sensor == NULL && buscar_sensor()) descartar_85 = true;
        bool leida = sensor != NULL && medir(&descartar_85);

        // En REPOSO, con lectura o sin ella, se suelta el bus y se vuelve a medir en un minuto
        if (en_reposo) {
            t_reposo_us = esp_timer_get_time();
            soltar_bus();
            continue;
        }
        if (leida) t_reposo_us = 0;
        int espera_ms = leida ? PERIODO_MS : (sensor != NULL ? ESPERA_FALLO_MS : 1000);
        vTaskDelay(pdMS_TO_TICKS(espera_ms));
    }
}

void sensor_temp_init(void)
{
    if (xTaskCreate(temp_task, "temp_task", 4096, NULL, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "No se pudo crear temp_task");
    }
}

void sensor_temp_modo_reposo(bool r)
{
    reposo = r;
}

bool sensor_temp_get(float *t)
{
    portENTER_CRITICAL(&mux);
    float temp = temp_c;
    bool ok = valida;
    int64_t t_lectura = t_lectura_us;
    portEXIT_CRITICAL(&mux);

    // Fuera de REPOSO la lectura tiene que ser reciente: la usa la seguridad del calentador
    int64_t caducidad = reposo ? CADUCIDAD_REPOSO_US : CADUCIDAD_US;
    if (!ok || esp_timer_get_time() - t_lectura > caducidad) return false;

    *t = temp;
    return true;
}
