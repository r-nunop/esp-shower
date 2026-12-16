#include "actuadores.h"
#include "config.h"
#include "bus_i2c.h"
#include "mcp23017.h"
#include "esp_log.h"

static const char *TAG = "ACTUADORES";

// Puerto A: bits 0-3 relés de la extensión, bit 4 buzzer, bit 5 relé de la válvula
#define MASCARA_SALIDAS 0x3F
#define BITS_RELES      0x0F
#define BIT_VALVULA     (1 << MCP_RELE_VALVULA)
#define OLAT_APAGADO    ((RELE_EXT_NIVEL_ON ? 0x00 : BITS_RELES) | (VALVULA_NIVEL_ON ? 0x00 : BIT_VALVULA))

static uint8_t olat = OLAT_APAGADO;
static bool iniciado = false;
static bool fallo = true;

// En la V1.0 no hay forma de quitar la alimentación a la extensión: si el MCP falla,
// la FSM pasa a ERROR y se sigue reescribiendo el puerto en cada vuelta
static void escribir(uint8_t nuevo)
{
    olat = nuevo;
    if (!iniciado) return;

    // Tras un fallo el chip puede haberse reiniciado: se vuelve a poner el puerto como salida
    esp_err_t ret = fallo ? mcp23017_configurar(olat, MASCARA_SALIDAS) : mcp23017_escribir(olat);
    if (ret == ESP_OK && fallo) ESP_LOGI(TAG, "MCP23017 disponible");
    if (ret != ESP_OK && !fallo) ESP_LOGE(TAG, "Fallo en el MCP23017");
    fallo = ret != ESP_OK;
}

// Todas las escrituras del puerto A pasan por aquí, para no pisar los otros bits
static void escribir_bit(int n, bool nivel)
{
    uint8_t nuevo = nivel ? (olat | (1 << n)) : (olat & ~(1 << n));
    if (nuevo != olat) escribir(nuevo);
}

static void rele_ext(int n, bool on)
{
    escribir_bit(n, on ? RELE_EXT_NIVEL_ON : !RELE_EXT_NIVEL_ON);
}

void actuadores_refrescar(void)
{
    if (!iniciado) iniciado = bus_i2c_init() == ESP_OK && mcp23017_init() == ESP_OK;
    escribir(olat);
}

void actuadores_init(void)
{
    actuadores_refrescar();
    if (fallo) ESP_LOGE(TAG, "MCP23017 no encontrado en 0x27 ni en 0x20");
}

bool actuadores_ok(void)
{
    return !fallo;
}

void actuadores_bomba(bool on)             { rele_ext(MCP_RELE_BOMBA, on); }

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
