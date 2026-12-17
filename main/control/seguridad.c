#include "seguridad.h"
#include "config.h"

codigo_error_t seguridad_evaluar(const lecturas_t *l, estado_t e)
{
    // El fallo del sensor de temperatura lo da la FSM, con un margen de TEMP_GRACIA_MS
    if (l->temp_valida && l->temp_c >= TEMP_SEGURIDAD_C) return ERR_SOBRETEMP;
    if (e == EST_PRECALENTAMIENTO && !l->nivel_ok) return ERR_NIVEL_BAJO;
    return ERR_NINGUNO;
}
