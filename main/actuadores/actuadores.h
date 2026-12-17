#pragma once
#include <stdbool.h>

void actuadores_init(void);
// Una vez por vuelta: reescribe el puerto A y reintenta el MCP23017 si ha fallado
void actuadores_refrescar(void);
void actuadores_bomba(bool on);
void actuadores_bomba_bandeja(bool on);
void actuadores_valvula_ducha(bool ducha);
void actuadores_calentador(bool on);
void actuadores_buzzer(bool on);
bool actuadores_ok(void);
