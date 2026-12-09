#include "actuadores.h"
#include "config.h"
#include "bus_i2c.h"
#include "mcp23017.h"
#include "driver/gpio.h"

// Puerto A: bits 0-3 relés de la extensión, bit 4 buzzer, bit 5 relé de la válvula
#define MASCARA_SALIDAS 0x3F
#define BITS_RELES      0x0F
#define BIT_VALVULA     (1 << MCP_RELE_VALVULA)
#define OLAT_APAGADO    ((RELE_EXT_NIVEL_ON ? 0x00 : BITS_RELES) | (VALVULA_NIVEL_ON ? 0x00 : BIT_VALVULA))

static uint8_t olat = OLAT_APAGADO;

// Todas las escrituras del puerto A pasan por aquí, para no pisar los otros bits
static void escribir_bit(int n, bool nivel)
{
    uint8_t nuevo = nivel ? (olat | (1 << n)) : (olat & ~(1 << n));
    if (nuevo == olat) return;

    if (mcp23017_escribir(MCP_PUERTO_A, nuevo) == ESP_OK) olat = nuevo;
}

static void rele_ext(int n, bool on)
{
    escribir_bit(n, on ? RELE_EXT_NIVEL_ON : !RELE_EXT_NIVEL_ON);
}

void actuadores_init(void)
{
#if !PLACA_DEVKIT
    gpio_set_level(PIN_RELE_BOMBA, !BOMBA_NIVEL_ON);
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << PIN_RELE_BOMBA,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io);
    gpio_set_level(PIN_RELE_BOMBA, !BOMBA_NIVEL_ON);
#endif

    if (bus_i2c_init() == ESP_OK && mcp23017_init() == ESP_OK) {
        mcp23017_configurar(MCP_PUERTO_A, OLAT_APAGADO, MASCARA_SALIDAS);
    }
}

bool actuadores_ok(void)
{
    return mcp23017_ok();
}

void actuadores_bomba(bool on)
{
#if PLACA_DEVKIT
    rele_ext(MCP_RELE_BOMBA, on);
#else
    gpio_set_level(PIN_RELE_BOMBA, on ? BOMBA_NIVEL_ON : !BOMBA_NIVEL_ON);
#endif
}

void actuadores_bomba_bandeja(bool on)
{
#if USAR_BOMBA_BANDEJA
    rele_ext(MCP_RELE_BANDEJA, on);
#else
    (void)on;
#endif
}

// Relé activado = válvula abierta
void actuadores_valvula_ducha(bool ducha)
{
    escribir_bit(MCP_RELE_VALVULA, ducha ? VALVULA_NIVEL_ON : !VALVULA_NIVEL_ON);
}

void actuadores_calentador(bool on)        { rele_ext(MCP_RELE_CALENTADOR, on); }

// Buzzer activo de 5 V en GPA4 (conector J11)
void actuadores_buzzer(bool on) { escribir_bit(MCP_BIT_BUZZER, on); }

void actuadores_todo_off(void)
{
    actuadores_calentador(false);
    actuadores_bomba(false);
    actuadores_bomba_bandeja(false);
    actuadores_valvula_ducha(false);
}
