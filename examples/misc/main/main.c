/**
 * @file main.c
 * @brief Temperature, aging offset, SQW mode and 32kHz output usage example
 *        for the DS3234 RTC component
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

#define TEST_AGING_OFFSET 10

static const char *TAG = "MISC_EXAMPLE";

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

    // Aging offset round-trip: write a known value, read it back, and
    // confirm they match. This is a self-contained check, no external
    // instrument needed.
    ESP_ERROR_CHECK(ds3234_set_aging_offset(&ds3234, TEST_AGING_OFFSET));
    int8_t aging_offset_readback;
    ESP_ERROR_CHECK(ds3234_get_aging_offset(&ds3234, &aging_offset_readback));
    if (aging_offset_readback == TEST_AGING_OFFSET) {
        ESP_LOGI(TAG, "Aging offset round-trip OK (wrote %d, read back %d)", TEST_AGING_OFFSET,
                 aging_offset_readback);
    } else {
        ESP_LOGE(TAG, "Aging offset round-trip FAILED (wrote %d, read back %d)", TEST_AGING_OFFSET,
                 aging_offset_readback);
    }

    // SQW and 32kHz output can't be verified from software alone - they
    // only change what appears on the SQW/INT and 32K pins. Set them here
    // and confirm the actual waveform with a scope/logic analyzer if you
    // have one.
    ESP_ERROR_CHECK(ds3234_set_sqw_mode(&ds3234, DS3234_1024HZ));
    ESP_LOGI(TAG, "SQW/INT pin set to 1.024kHz output - verify with a scope if available");

    ESP_ERROR_CHECK(ds3234_enable_32khz_output(&ds3234, true));
    ESP_LOGI(TAG, "32K pin output enabled - verify with a scope if available");

    while (1) {
        float temperature_celsius;
        ESP_ERROR_CHECK(ds3234_get_temperature(&ds3234, &temperature_celsius));

        bool oscillator_stopped;
        ESP_ERROR_CHECK(ds3234_get_oscillator_stop_flag(&ds3234, &oscillator_stopped));

        ESP_LOGI(TAG, "temperature=%.2fC  oscillator_stop_flag=%d", temperature_celsius, oscillator_stopped);

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
