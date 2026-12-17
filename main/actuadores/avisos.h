#pragma once
#include <stdbool.h>
#include "tipos.h"

void avisos_init(void);
void avisos_lanzar(aviso_t a);
void avisos_update(void);
// true mientras quedan pitidos: la FSM no se pone en modo lento hasta que acaben
bool avisos_activos(void);
