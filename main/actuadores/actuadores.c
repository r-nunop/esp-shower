#include "actuadores.h"
#include "config.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "ACTUADORES";

static bool ok = false;

static void escribir(gpio_num_t pin, bool on, int nivel_on)
{
    gpio_set_level(pin, on ? nivel_on : !nivel_on);
}

// Se pone el nivel de apagado antes y después de configurar el pin como salida,
// para que el relé no llegue a activarse durante la configuración
static bool configurar_salida(gpio_num_t pin, int nivel_on)
{
    escribir(pin, false, nivel_on);
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t ret = gpio_config(&cfg);
    escribir(pin, false, nivel_on);
    if (ret != ESP_OK) ESP_LOGE(TAG, "No se pudo configurar el GPIO%d (%s)", pin, esp_err_to_name(ret));
    return ret == ESP_OK;
}

void actuadores_init(void)
{
    // El relé 4 se deja apagado aunque no se use la bomba de la bandeja, para que no quede al aire
    ok = configurar_salida(PIN_RELE_BOMBA, RELE_NIVEL_ON);
    ok = configurar_salida(PIN_RELE_CALENTADOR, RELE_NIVEL_ON) && ok;
    ok = configurar_salida(PIN_RELE_VALVULA, RELE_NIVEL_ON) && ok;
    ok = configurar_salida(PIN_RELE_BANDEJA, RELE_NIVEL_ON) && ok;
    ok = configurar_salida(PIN_BUZZER, BUZZER_NIVEL_ON) && ok;
}

bool actuadores_ok(void)
{
    return ok;
}

void actuadores_bomba(bool on)             { escribir(PIN_RELE_BOMBA, on, RELE_NIVEL_ON); }

void actuadores_bomba_bandeja(bool on)
{
#if USAR_BOMBA_BANDEJA
    escribir(PIN_RELE_BANDEJA, on, RELE_NIVEL_ON);
#else
    (void)on;
#endif
}

// Relé activado = válvula abierta (COM a +12 V, NO al cable que abre y NC al que cierra)
void actuadores_valvula_ducha(bool ducha)  { escribir(PIN_RELE_VALVULA, ducha, RELE_NIVEL_ON); }

void actuadores_calentador(bool on)        { escribir(PIN_RELE_CALENTADOR, on, RELE_NIVEL_ON); }

// Buzzer activo, directo a GPIO14
void actuadores_buzzer(bool on)            { escribir(PIN_BUZZER, on, BUZZER_NIVEL_ON); }
