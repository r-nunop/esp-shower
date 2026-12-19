#pragma once
#include <stdbool.h>

void actuadores_init(void);
void actuadores_bomba(bool on);
void actuadores_bomba_bandeja(bool on);
void actuadores_valvula_ducha(bool ducha);
void actuadores_calentador(bool on);
void actuadores_buzzer(bool on);
// false si no se pudieron configurar los GPIO de los relés o del buzzer
bool actuadores_ok(void);
