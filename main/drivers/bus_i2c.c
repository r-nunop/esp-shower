#include "bus_i2c.h"
#include "config.h"
#include "esp_log.h"

static const char *TAG = "I2C";

static i2c_master_bus_handle_t bus = NULL;

esp_err_t bus_i2c_init(void)
{
    if (bus != NULL) return ESP_OK;

    i2c_master_bus_config_t cfg = {
        .i2c_port = -1,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t ret = i2c_new_master_bus(&cfg, &bus);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo crear el bus (%s)", esp_err_to_name(ret));
        bus = NULL;
    }
    return ret;
}

i2c_master_bus_handle_t bus_i2c_handle(void)
{
    return bus;
}
