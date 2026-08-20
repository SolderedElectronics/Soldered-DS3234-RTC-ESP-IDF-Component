/**
 * @file main.c
 * @brief Alarm 1 re-arm/retrigger usage example for the DS3234 RTC component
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

#define NUM_CYCLES 5
#define SECONDS_UNTIL_ALARM 5

static const char *TAG = "RETRIGGER_EXAMPLE";

/* Adds seconds_to_add to t's sec/min/hour, carrying between fields.
 * Simplified for this test: does not roll date/month/year over if hour
 * wraps past 24, which is fine for a short same-day retrigger test. */
static void add_seconds_to_time(ds3234_datetime_t *t, int seconds_to_add)
{
    int total_sec = t->sec + seconds_to_add;
    t->sec = total_sec % 60;

    int total_min = t->min + total_sec / 60;
    t->min = total_min % 60;

    t->hour = (t->hour + total_min / 60) % 24;
}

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

    ds3234_datetime_t start_time = {
        .sec = 0,
        .min = 0,
        .hour = 1,
        .weekday = 2,
        .date = 23,
        .month = 3,
        .year = 2026,
    };
    ESP_ERROR_CHECK(ds3234_set_time(&ds3234, &start_time));

    // Clear any stale flag from a previous run before the first cycle.
    ESP_ERROR_CHECK(ds3234_clear_alarm_flag(&ds3234, DS3234_ALARM_1));

    for (int cycle = 1; cycle <= NUM_CYCLES; cycle++) {
        ds3234_datetime_t now;
        ESP_ERROR_CHECK(ds3234_get_time(&ds3234, &now));

        ds3234_datetime_t target = now;
        add_seconds_to_time(&target, SECONDS_UNTIL_ALARM);

        ds3234_alarm1_t alarm1 = {
            .sec = target.sec,
            .min = target.min,
            .hour = target.hour,
            .mode = DS3234_ALARM1_MATCH_HR_MIN_SEC,
        };
        ESP_ERROR_CHECK(ds3234_set_alarm1(&ds3234, &alarm1));

        ESP_LOGI(TAG, "cycle %d/%d: armed for %02d:%02d:%02d", cycle, NUM_CYCLES, target.hour, target.min,
                 target.sec);

        bool fired = false;
        while (!fired) {
            ESP_ERROR_CHECK(ds3234_get_time(&ds3234, &now));

            bool alarm1_fired, alarm2_fired;
            ESP_ERROR_CHECK(ds3234_get_alarm_flags(&ds3234, &alarm1_fired, &alarm2_fired));

            ESP_LOGI(TAG, "  %02d:%02d:%02d  alarm1_fired=%d", now.hour, now.min, now.sec, alarm1_fired);

            if (alarm1_fired) {
                ESP_LOGI(TAG, "cycle %d/%d: fired, clearing flag", cycle, NUM_CYCLES);
                ESP_ERROR_CHECK(ds3234_clear_alarm_flag(&ds3234, DS3234_ALARM_1));
                fired = true;
            }

            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }

    ESP_LOGI(TAG, "All %d retrigger cycles fired and cleared successfully.", NUM_CYCLES);

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
