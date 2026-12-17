idf_component_register(
    SRCS
        "main.c"
        "red/wifi_manager.c"
        "red/thingsboard.c"
        "red/ota.c"
        "sensores/sensor_temperatura.c"
        "sensores/sensor_turbidez.c"
        "sensores/sensor_nivel.c"
        "actuadores/actuadores.c"
        "drivers/bus_i2c.c"
        "drivers/mcp23017.c"
        "drivers/ads1115.c"
        "control/energia.c"
        "pantalla/pantalla.c"
        "actuadores/avisos.c"
        "control/seguridad.c"
        "control/maquina_estados.c"
    INCLUDE_DIRS "." "control" "actuadores" "pantalla" "drivers" "sensores" "red"
    PRIV_REQUIRES
        nvs_flash esp_wifi esp_netif esp_event spiffs esp_http_server
        esp_http_client esp_https_ota app_update esp-tls mqtt json
        driver esp_timer esp_pm esp_lcd
)
