#include "avisos.h"
#include "actuadores.h"
#include "esp_timer.h"

// Pitidos pendientes: cada pulso es un tiempo encendido y otro apagado
static int pulsos_restantes = 0;
static int64_t duracion_pulso_us = 0;
static int64_t t_ultimo_us = 0;
static bool pitando = false;

void avisos_init(void)
{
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

    t_ultimo_us = esp_timer_get_time();
    pitando = pulsos_restantes > 0;
    actuadores_buzzer(pitando);
}

bool avisos_activos(void)
{
    return pulsos_restantes > 0;
}

void avisos_update(void)
{
    int64_t ahora = esp_timer_get_time();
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
