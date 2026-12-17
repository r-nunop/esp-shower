#pragma once
#include <stdbool.h>

void sensor_temp_init(void);
bool sensor_temp_get(float *temp_c);
// En REPOSO se mide una vez por minuto y se suelta el bus entre medidas
void sensor_temp_modo_reposo(bool reposo);
