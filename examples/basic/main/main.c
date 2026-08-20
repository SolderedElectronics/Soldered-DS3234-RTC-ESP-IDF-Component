/**
 * @file main.c
 * @brief Basic time set/get usage example for the DS3234 RTC component
 * @author Soldered Electronics
 */

#include "driver/spi_common.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"
#include "soldered_ds3234.h"

#include <freertos/FreeRTOS.h>

#define PIN_MOSI GPIO_NUM_11
#define PIN_MISO GPIO_NUM_13
#define PIN_SCK GPIO_NUM_12
#define PIN_CS GPIO_NUM_10

void app_main(void)
{
    spi_bus_config_t spi_bus = {
        .mosi_io_num = PIN_MOSI,
        .miso_io_num = PIN_MISO,
        .sclk_io_num = PIN_SCK,
        .quadhd_io_num = -1,
        .quadwp_io_num = -1,
        .max_transfer_sz = 8,
    };

    spi_bus_initialize(SPI2_HOST, &spi_bus, SPI_DMA_DISABLED);

    ds3234_t ds3234 = {
        .clock_speed_hz = 100000,
        .cs_pin = PIN_CS,
        .host = SPI2_HOST,
    };

    ESP_ERROR_CHECK(ds3234_init(&ds3234));

    ds3234_datetime_t ds3234_datetime = {
        .sec = 10,
        .min = 30,
        .hour = 2,
        .weekday = 2,
        .date = 23,
        .month = 3,
        .year = 2026
    };

    ESP_ERROR_CHECK(ds3234_set_time(&ds3234, &ds3234_datetime));

    while (1) {
        ds3234_datetime_t now;
        ESP_ERROR_CHECK(ds3234_get_time(&ds3234, &now));
        ESP_LOGI("MAIN", "sec %d min %d hour %d", now.sec, now.min, now.hour);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
