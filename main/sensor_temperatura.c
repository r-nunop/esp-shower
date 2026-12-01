#include "sensor_temperatura.h"
#include "config.h"

#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "onewire_bus.h"
#include "ds18b20.h"

static const char *TAG = "sensor_temp";

#define TEMP_TIMEOUT_US       (3000000LL) // 3 s sin lectura válida -> desconectado
#define TEMP_MIN_VALIDA_C     (-10.0f)
#define TEMP_MAX_VALIDA_C     (100.0f)
#define TEMP_TASK_STACK       4096
#define TEMP_TASK_PRIO        4

static onewire_bus_handle_t s_bus = NULL;
static ds18b20_device_handle_t s_ds18b20 = NULL;

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static float s_temp_c = 0.0f;
static bool s_valida = false;
static int64_t s_ultima_lectura_us = 0;

static bool buscar_ds18b20(void)
{
    if (s_bus == NULL) {
        return false;
    }

    onewire_device_iter_handle_t iter = NULL;
    onewire_device_t dev;
    esp_err_t err = onewire_new_device_iter(s_bus, &iter);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Error creando iterador 1-Wire: %s", esp_err_to_name(err));
        return false;
    }

    bool encontrado = false;
    do {
        err = onewire_device_iter_get_next(iter, &dev);
        if (err == ESP_OK) {
            ds18b20_config_t ds_cfg = {};
            if (ds18b20_new_device_from_enumeration(&dev, &ds_cfg, &s_ds18b20) == ESP_OK) {
                ds18b20_set_resolution(s_ds18b20, DS18B20_RESOLUTION_12B);
                ESP_LOGI(TAG, "DS18B20 detectado en GPIO %d (ROM: %016" PRIx64 ")",
                         PIN_ONEWIRE, dev.address);
                encontrado = true;
                break;
            }
        }
    } while (err != ESP_ERR_NOT_FOUND);

    onewire_del_device_iter(iter);
    return encontrado;
}

static void temp_task(void *arg)
{
    (void)arg;
    // El DS18B20 devuelve 85.0 °C por defecto al encenderse antes de convertir
    bool descartar_85 = true;

    while (1) {
        if (s_ds18b20 == NULL) {
            if (!buscar_ds18b20()) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            descartar_85 = true;
        }

        // Conversión a 12 bits (~750 ms): bloquea solo esta tarea, nunca a fsm_task
        esp_err_t err = ds18b20_trigger_temperature_conversion(s_ds18b20);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Fallo al disparar conversión: %s", esp_err_to_name(err));
            descartar_85 = true;
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        float temp = 0.0f;
        err = ds18b20_get_temperature(s_ds18b20, &temp);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Fallo al leer temperatura (CRC/bus): %s", esp_err_to_name(err));
            descartar_85 = true;
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        bool es_85_arranque = descartar_85 && (fabsf(temp - 85.0f) < 0.01f);
        bool fuera_de_rango = isnan(temp) || (temp < TEMP_MIN_VALIDA_C) || (temp > TEMP_MAX_VALIDA_C);

        if (es_85_arranque || fuera_de_rango) {
            ESP_LOGW(TAG, "Lectura descartada: %.2f C", temp);
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        descartar_85 = false;

        portENTER_CRITICAL(&s_mux);
        s_temp_c = temp;
        s_valida = true;
        s_ultima_lectura_us = esp_timer_get_time();
        portEXIT_CRITICAL(&s_mux);

        ESP_LOGI(TAG, "Temperatura: %.2f C", temp);
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

void sensor_temp_init(void)
{
    if (s_bus != NULL) {
        return;
    }

    onewire_bus_config_t bus_config = {
        .bus_gpio_num = PIN_ONEWIRE,
    };
    onewire_bus_rmt_config_t rmt_config = {
        .max_rx_bytes = 10,
    };

    esp_err_t err = onewire_new_bus_rmt(&bus_config, &rmt_config, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar el bus 1-Wire en GPIO %d: %s",
                 PIN_ONEWIRE, esp_err_to_name(err));
        return;
    }

    if (!buscar_ds18b20()) {
        ESP_LOGW(TAG, "DS18B20 no encontrado en arranque; reintentando en segundo plano");
    }

    if (xTaskCreate(temp_task, "temp_task", TEMP_TASK_STACK, NULL, TEMP_TASK_PRIO, NULL) != pdPASS) {
        ESP_LOGE(TAG, "No se pudo crear temp_task");
    }
}

bool sensor_temp_get(float *temp_c)
{
    if (temp_c == NULL) {
        return false;
    }

    float temp_local;
    bool valida_local;
    int64_t timestamp_local;

    portENTER_CRITICAL(&s_mux);
    temp_local = s_temp_c;
    valida_local = s_valida;
    timestamp_local = s_ultima_lectura_us;
    portEXIT_CRITICAL(&s_mux);

    if (!valida_local || (esp_timer_get_time() - timestamp_local) > TEMP_TIMEOUT_US) {
        return false;
    }

    *temp_c = temp_local;
    return true;
}