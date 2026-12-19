#include "sensor_turbidez.h"
#include "config.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali_scheme.h"

static const char *TAG = "TURBIDEZ";

static adc_oneshot_unit_handle_t unidad = NULL;
static adc_channel_t canal;
static adc_cali_handle_t cali = NULL;
static bool listo = false;
static bool avisado_sin_cali = false;

static void crear_calibracion(void)
{
#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t cfg = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_line_fitting(&cfg, &cali) != ESP_OK) cali = NULL;
#endif
}

void sensor_turbidez_init(void)
{
    adc_unit_t u;
    if (adc_oneshot_io_to_channel(PIN_TURBIDEZ, &u, &canal) != ESP_OK || u != ADC_UNIT_1) {
        ESP_LOGE(TAG, "El GPIO%d no es del ADC1", PIN_TURBIDEZ);
        return;
    }

    if (unidad == NULL) {
        adc_oneshot_unit_init_cfg_t ucfg = { .unit_id = ADC_UNIT_1 };
        if (adc_oneshot_new_unit(&ucfg, &unidad) != ESP_OK) {
            unidad = NULL;
            return;
        }
    }

    adc_oneshot_chan_cfg_t ccfg = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
    if (adc_oneshot_config_channel(unidad, canal, &ccfg) != ESP_OK) return;

    if (cali == NULL) crear_calibracion();
    listo = true;
}

// Lectura en mV en el pin, después del divisor
static bool leer_mv(int *mv)
{
    int raw;
    if (adc_oneshot_read(unidad, canal, &raw) != ESP_OK) return false;
    if (cali != NULL) return adc_cali_raw_to_voltage(cali, raw, mv) == ESP_OK;

    // Sin calibración: conversión aproximada
    if (!avisado_sin_cali) {
        ESP_LOGW(TAG, "ADC sin calibrar: se usa una conversión aproximada");
        avisado_sin_cali = true;
    }
    *mv = raw * 3100 / 4095;
    return true;
}

bool sensor_turbidez_leer(float *voltios, float *pct)
{
    // Por si el ADC no se pudo iniciar al arrancar
    if (!listo) sensor_turbidez_init();
    if (!listo) return false;

    // Media de varias muestras para filtrar el ruido.
    float suma_mv = 0.0f;
    for (int i = 0; i < TURBIDEZ_MUESTRAS; i++) {
        int mv;
        if (!leer_mv(&mv)) return false;
        suma_mv += mv;
    }
    // Se deshace el divisor 10k/10k para tener los voltios a la salida del sensor
    float v = suma_mv / TURBIDEZ_MUESTRAS / 1000.0f * TURBIDEZ_FACTOR_DIVISOR;

    // El sensor baja de tensión cuando el agua se ensucia: se invierte la escala
    // para que 0 % sea agua limpia y 100 % agua muy turbia.
    float p = (TURBIDEZ_V_LIMPIA - v) * 100.0f / (TURBIDEZ_V_LIMPIA - TURBIDEZ_V_TURBIA);
    if (p < 0.0f) p = 0.0f;
    if (p > 100.0f) p = 100.0f;

    *voltios = v;
    *pct = p;
    return true;
}
