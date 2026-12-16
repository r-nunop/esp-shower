#pragma once
#include <stdint.h>
#include "esp_err.h"

esp_err_t mcp23017_init(void);
esp_err_t mcp23017_configurar(uint8_t olat, uint8_t salidas);
esp_err_t mcp23017_escribir(uint8_t olat);
