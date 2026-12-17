#include "sensor_turbidez.h"
#include "config.h"
#include "bus_i2c.h"
#include "ads1115.h"

static bool listo = false;

void sensor_turbidez_init(void)
{
    if (bus_i2c_init() != ESP_OK) return;
    listo = (ads1115_init() == ESP_OK);
}

bool sensor_turbidez_leer(float *voltios, float *pct)
{
    // Por si la extensión no respondía al arrancar
    if (!listo) sensor_turbidez_init();
    if (!listo) return false;

    // Media de varias muestras para filtrar el ruido.
    float suma = 0.0f;
    for (int i = 0; i < TURBIDEZ_MUESTRAS; i++) {
        float v;
        if (ads1115_leer_v(TURBIDEZ_CANAL_ADS, &v) != ESP_OK) return false;
        suma += v;
    }
    float v = suma / TURBIDEZ_MUESTRAS;

    // El sensor baja de tensión cuando el agua se ensucia: se invierte la escala
    // para que 0 % sea agua limpia y 100 % agua muy turbia.
    float p = (TURBIDEZ_V_LIMPIA - v) * 100.0f / (TURBIDEZ_V_LIMPIA - TURBIDEZ_V_TURBIA);
    if (p < 0.0f) p = 0.0f;
    if (p > 100.0f) p = 100.0f;

    *voltios = v;
    *pct = p;
    return true;
}
