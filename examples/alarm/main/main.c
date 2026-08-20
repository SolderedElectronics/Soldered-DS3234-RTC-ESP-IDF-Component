/**
 * @file main.c
 * @brief Alarm 1 and alarm 2 usage example for the DS3234 RTC component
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

static const char *TAG = "ALARM_EXAMPLE";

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

    // Set a known starting time, 5 seconds before the alarm target, so the
    // minute rollover (55s -> 00s, hour:00 -> hour:01) is part of the test.
    ds3234_datetime_t start_time = {
        .sec = 55,
        .min = 0,
        .hour = 1,
        .weekday = 2,
        .date = 23,
        .month = 3,
        .year = 2026,
    };
    ESP_ERROR_CHECK(ds3234_set_time(&ds3234, &start_time));

    ds3234_alarm1_t alarm1 = {
        .sec = 0,
        .min = 1,
        .hour = 1,
        .mode = DS3234_ALARM1_MATCH_HR_MIN_SEC,
    };
    ESP_ERROR_CHECK(ds3234_set_alarm1(&ds3234, &alarm1));

    // Alarm 2 has no seconds field/match, so give it its own, later minute
    // target so it doesn't just fire alongside alarm 1.
    ds3234_alarm2_t alarm2 = {
        .min = 2,
        .hour = 1,
        .mode = DS3234_ALARM2_MATCH_HR_MIN,
    };
    ESP_ERROR_CHECK(ds3234_set_alarm2(&ds3234, &alarm2));

    // Make sure any stale flags from a previous run don't give a false
    // positive on the very first check below.
    ESP_ERROR_CHECK(ds3234_clear_alarm_flag(&ds3234, DS3234_ALARM_1));
    ESP_ERROR_CHECK(ds3234_clear_alarm_flag(&ds3234, DS3234_ALARM_2));

    bool alarm1_cleared_after_fire = false;
    bool alarm2_cleared_after_fire = false;

    while (1) {
        ds3234_datetime_t now;
        ESP_ERROR_CHECK(ds3234_get_time(&ds3234, &now));

        bool alarm1_fired, alarm2_fired;
        ESP_ERROR_CHECK(ds3234_get_alarm_flags(&ds3234, &alarm1_fired, &alarm2_fired));

        ESP_LOGI(TAG, "%02d:%02d:%02d  alarm1_fired=%d alarm2_fired=%d", now.hour, now.min, now.sec,
                 alarm1_fired, alarm2_fired);

        if (alarm1_fired && !alarm1_cleared_after_fire) {
            ESP_LOGI(TAG, "Alarm 1 fired! Clearing flag.");
            ESP_ERROR_CHECK(ds3234_clear_alarm_flag(&ds3234, DS3234_ALARM_1));
            alarm1_cleared_after_fire = true;
        }

        if (alarm2_fired && !alarm2_cleared_after_fire) {
            ESP_LOGI(TAG, "Alarm 2 fired! Clearing flag.");
            ESP_ERROR_CHECK(ds3234_clear_alarm_flag(&ds3234, DS3234_ALARM_2));
            alarm2_cleared_after_fire = true;
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
