/**
 * @file soldered_ds3234.h
 * @brief Public API for the DS3234 SPI real-time clock component
 * @author Soldered Electronics
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <esp_err.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>

/**
 * @brief Output rate for the SQW/INT pin.
 *
 * DS3234_INT switches the pin from square-wave output to interrupt mode,
 * driven low when an enabled alarm fires.
 */
typedef enum {
    DS3234_1HZ,
    DS3234_1024HZ,
    DS3234_4096HZ,
    DS3234_8192HZ,
    DS3234_INT
} ds3234_output_rate_t;

/**
 * @brief Alarm 1 match mode (seconds-resolution alarm).
 *
 * DATE_HR_MIN_SEC matches ds3234_alarm1_t::date (day of month);
 * DAY_HR_MIN_SEC matches ds3234_alarm1_t::day (day of week) instead.
 */
typedef enum {
    DS3234_ALARM1_EVERY_SECOND,
    DS3234_ALARM1_MATCH_SEC,
    DS3234_ALARM1_MATCH_MIN_SEC,
    DS3234_ALARM1_MATCH_HR_MIN_SEC,
    DS3234_ALARM1_MATCH_DATE_HR_MIN_SEC,
    DS3234_ALARM1_MATCH_DAY_HR_MIN_SEC
} ds3234_alarm1_mode_t;

/**
 * @brief Alarm 2 match mode (minute-resolution alarm, fires on :00 seconds).
 *
 * DATE_HR_MIN matches ds3234_alarm2_t::date (day of month);
 * DAY_HR_MIN matches ds3234_alarm2_t::day (day of week) instead.
 */
typedef enum {
    DS3234_ALARM2_EVERY_MINUTE,
    DS3234_ALARM2_MATCH_MIN,
    DS3234_ALARM2_MATCH_HR_MIN,
    DS3234_ALARM2_MATCH_DATE_HR_MIN,
    DS3234_ALARM2_MATCH_DAY_HR_MIN
} ds3234_alarm2_mode_t;

/**
 * @brief DS3234 device instance.
 *
 * Caller fills @c host, @c cs_pin and @c clock_speed_hz before calling
 * ds3234_init(). @c handle is set internally by ds3234_init() and must
 * not be modified by the caller.
 */
typedef struct {
    spi_device_handle_t handle;     /**< Set by ds3234_init(), do not modify. */
    spi_host_device_t host;         /**< SPI host to attach the device to. */
    gpio_num_t cs_pin;               /**< Chip-select GPIO. */
    int clock_speed_hz;              /**< SPI clock speed, max 4 MHz per datasheet. */
} ds3234_t;

/**
 * @brief Calendar date and time.
 *
 * @c year is the full year (e.g. 2026); the driver derives the
 * register's century bit internally, so the caller never deals with it.
 */
typedef struct {
    uint8_t sec;      /**< 0-59 */
    uint8_t min;      /**< 0-59 */
    uint8_t hour;      /**< 0-23. Driver always operates the chip in 24-hour mode. */
    uint8_t weekday;  /**< 1-7, day of week */
    uint8_t date;      /**< 1-31, day of month */
    uint8_t month;    /**< 1-12 */
    uint16_t year;    /**< Full year, e.g. 2026 */
} ds3234_datetime_t;

/**
 * @brief Alarm 1 configuration (seconds resolution).
 *
 * Only the fields relevant to @c mode are used; see ds3234_alarm1_mode_t.
 */
typedef struct {
    uint8_t sec;
    uint8_t min;
    uint8_t hour;
    uint8_t day;       /**< Day of week, used only by DAY_HR_MIN_SEC modes. */
    uint8_t date;      /**< Day of month, used only by DATE_HR_MIN_SEC modes. */
    ds3234_alarm1_mode_t mode;
} ds3234_alarm1_t;

/**
 * @brief Alarm 2 configuration (minute resolution).
 *
 * Only the fields relevant to @c mode are used; see ds3234_alarm2_mode_t.
 */
typedef struct {
    uint8_t min;
    uint8_t hour;
    uint8_t day;       /**< Day of week, used only by DAY_HR_MIN modes. */
    uint8_t date;      /**< Day of month, used only by DATE_HR_MIN modes. */
    ds3234_alarm2_mode_t mode;
} ds3234_alarm2_t;

/**
 * @brief Identifies which alarm an operation targets.
 */
typedef enum {
    DS3234_ALARM_1,
    DS3234_ALARM_2
} ds3234_alarm_id_t;

/**
 * @brief Attach the DS3234 to the SPI bus and configure the device.
 *
 * @param[in,out] ds3234 Device instance; caller-set fields (host, cs_pin,
 *                        clock_speed_hz, hour_mode) must be filled in before
 *                        the call, @c handle is filled in by this function.
 *
 * @return ESP_OK on success, or an error from spi_bus_add_device().
 */
esp_err_t ds3234_init(ds3234_t *ds3234);

/**
 * @brief Read the current date and time.
 *
 * @param[in]  ds3234 Device instance.
 * @param[out] out    Current date and time.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_get_time(ds3234_t *ds3234, ds3234_datetime_t *out);

/**
 * @brief Set the current date and time.
 *
 * @param[in] ds3234 Device instance.
 * @param[in] in     Date and time to write.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_set_time(ds3234_t *ds3234, const ds3234_datetime_t *in);

/**
 * @brief Configure alarm 1.
 *
 * @param[in] ds3234 Device instance.
 * @param[in] in     Alarm 1 configuration.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_set_alarm1(ds3234_t *ds3234, const ds3234_alarm1_t *in);

/**
 * @brief Configure alarm 2.
 *
 * @param[in] ds3234 Device instance.
 * @param[in] in     Alarm 2 configuration.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_set_alarm2(ds3234_t *ds3234, const ds3234_alarm2_t *in);

/**
 * @brief Read the alarm-fired flags from the status register.
 *
 * @param[in]  ds3234        Device instance.
 * @param[out] alarm1_fired  Set to true if alarm 1 has fired since last cleared.
 * @param[out] alarm2_fired  Set to true if alarm 2 has fired since last cleared.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_get_alarm_flags(ds3234_t *ds3234, bool *alarm1_fired, bool *alarm2_fired);

/**
 * @brief Clear an alarm-fired flag in the status register.
 *
 * @param[in] ds3234 Device instance.
 * @param[in] id     Which alarm's flag to clear.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_clear_alarm_flag(ds3234_t *ds3234, ds3234_alarm_id_t id);

/**
 * @brief Configure the SQW/INT pin's output rate.
 *
 * @param[in] ds3234 Device instance.
 * @param[in] rate   Desired square-wave rate, or DS3234_INT for interrupt mode.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_set_sqw_mode(ds3234_t *ds3234, ds3234_output_rate_t rate);

/**
 * @brief Enable or disable the dedicated 32kHz output pin.
 *
 * @param[in] ds3234 Device instance.
 * @param[in] enable true to enable the 32kHz output, false to disable it.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_enable_32khz_output(ds3234_t *ds3234, bool enable);

/**
 * @brief Read the oscillator stop flag (OSF).
 *
 * Set by the DS3234 when the oscillator has stopped or lost power at some
 * point, which means the time may be invalid until it is set again.
 *
 * @param[in]  ds3234 Device instance.
 * @param[out] out    true if the oscillator has stopped since last cleared.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_get_oscillator_stop_flag(ds3234_t *ds3234, bool *out);

/**
 * @brief Read the on-chip temperature sensor.
 *
 * @param[in]  ds3234      Device instance.
 * @param[out] out_celsius Temperature in degrees Celsius, 0.25 degree resolution.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_get_temperature(ds3234_t *ds3234, float *out_celsius);

/**
 * @brief Set the oscillator aging offset (crystal trim).
 *
 * @param[in] ds3234 Device instance.
 * @param[in] offset Signed aging offset value, see datasheet for effect on
 *                    oscillator frequency.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_set_aging_offset(ds3234_t *ds3234, int8_t offset);

/**
 * @brief Read the oscillator aging offset (crystal trim).
 *
 * @param[in]  ds3234 Device instance.
 * @param[out] out    Signed aging offset value currently set.
 *
 * @return ESP_OK on success, or an error from the underlying SPI transfer.
 */
esp_err_t ds3234_get_aging_offset(ds3234_t *ds3234, int8_t *out);

#ifdef __cplusplus
}
#endif
