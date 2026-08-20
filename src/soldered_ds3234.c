/**
 * @file soldered_ds3234.c
 * @brief Implementation for the DS3234 SPI real-time clock component
 * @author Soldered Electronics
 */

#include <esp_err.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_log.h>
#include <stdint.h>

#include "soldered_ds3234.h"

static const char *TAG = "DS3234";

static esp_err_t reg_read(ds3234_t *ds3234, uint8_t addr, uint8_t *data, size_t len)
{
    spi_transaction_t t = {
        .cmd = addr,
        .length = len * 8,
        .tx_buffer = NULL,
        .rx_buffer = data,
    };

    gpio_set_level(ds3234->cs_pin, 0);
    esp_err_t err = spi_device_transmit(ds3234->handle, &t);
    gpio_set_level(ds3234->cs_pin, 1);

    return err;
}

static esp_err_t reg_write(ds3234_t *ds3234, uint8_t addr, const uint8_t *data, size_t len)
{
    spi_transaction_t t = {
        .cmd = addr | 0x80, // set write bit
        .length = len * 8,
        .tx_buffer = data,
        .rx_buffer = NULL,
    };

    gpio_set_level(ds3234->cs_pin, 0);
    esp_err_t err = spi_device_transmit(ds3234->handle, &t);
    gpio_set_level(ds3234->cs_pin, 1);

    return err;
}

static uint8_t bcd_to_bin(uint8_t bcd)
{
    return ((bcd >> 4) * 10 + (bcd & 0x0F));
}

static uint8_t bin_to_bcd(uint8_t bin)
{
    return ((bin / 10) << 4 | (bin % 10));
}

esp_err_t ds3234_init(ds3234_t *ds3234)
{
    esp_err_t err;

    gpio_config_t cs_config = {
        .pin_bit_mask = 1ULL << ds3234->cs_pin,
                             .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&cs_config);
    gpio_set_level(ds3234->cs_pin, 1); // deselected

    spi_device_interface_config_t dev_config = {
        .mode = 3,
        .clock_speed_hz = ds3234->clock_speed_hz,
        .spics_io_num = -1, // CS driven manually, see reg_read/reg_write
        .queue_size = 1,
        .command_bits = 8,
    };

    err = spi_bus_add_device(ds3234->host, &dev_config, &ds3234->handle);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Successfully initialized!");
    } else {
        ESP_LOGE(TAG, "Error");
    }

    return err;
}

esp_err_t ds3234_get_time(ds3234_t *ds3234, ds3234_datetime_t *out)
{
    esp_err_t err;
    uint8_t buf[7];

    err = reg_read(ds3234, 0x00, buf, 7);

    if (err != ESP_OK) {
        return err;
    }

    out->sec = bcd_to_bin(buf[0] & 0x7F);
    out->min = bcd_to_bin(buf[1] & 0x7F);
    out->hour = bcd_to_bin(buf[2] & 0x3F);
    out->weekday = buf[3] & 0x07;
    out->date = bcd_to_bin(buf[4] & 0x3F);
    out->month = bcd_to_bin(buf[5] & 0x1F);
    out->year = (buf[5] & 0x80 ? 2000 : 1900) + bcd_to_bin(buf[6]);

    return err;
}

esp_err_t ds3234_set_time(ds3234_t *ds3234, const ds3234_datetime_t *in)
{
    uint8_t buf[7];

    buf[0] = bin_to_bcd(in->sec) & 0x7F;
    buf[1] = bin_to_bcd(in->min) & 0x7F;
    buf[2] = bin_to_bcd(in->hour) & 0x3F;
    buf[3] = in->weekday & 0x07;
    buf[4] = bin_to_bcd(in->date) & 0x3F;
    buf[5] = (bin_to_bcd(in->month) & 0x1F) | (in->year >= 2000 ? 0x80 : 0);
    buf[6] = bin_to_bcd(in->year % 100) & 0xFF;

    return reg_write(ds3234, 0x00, buf, 7);
}

esp_err_t ds3234_set_alarm1(ds3234_t *ds3234, const ds3234_alarm1_t *in)
{
    uint8_t m1, m2, m3, m4, dydt;
    uint8_t buf[4];

    switch (in->mode) {
    case DS3234_ALARM1_EVERY_SECOND:
        m1 = 1; m2 = 1; m3 = 1; m4 = 1; dydt = 0;
        break;
    case DS3234_ALARM1_MATCH_SEC:
        m1 = 0; m2 = 1; m3 = 1; m4 = 1; dydt = 0;
        break;
    case DS3234_ALARM1_MATCH_MIN_SEC:
        m1 = 0; m2 = 0; m3 = 1; m4 = 1; dydt = 0;
        break;
    case DS3234_ALARM1_MATCH_HR_MIN_SEC:
        m1 = 0; m2 = 0; m3 = 0; m4 = 1; dydt = 0;
        break;
    case DS3234_ALARM1_MATCH_DAY_HR_MIN_SEC:
        m1 = 0; m2 = 0; m3 = 0; m4 = 0; dydt = 1;
        break;
    case DS3234_ALARM1_MATCH_DATE_HR_MIN_SEC:
        m1 = 0; m2 = 0; m3 = 0; m4 = 0; dydt = 0;
        break;
    default:
        return ESP_ERR_INVALID_ARG;
    }

    buf[0] = (bin_to_bcd(in->sec) & 0x7F) | (m1 << 7);
    buf[1] = (bin_to_bcd(in->min) & 0x7F) | (m2 << 7);
    buf[2] = (bin_to_bcd(in->hour) & 0x3F) | (m3 << 7);
    buf[3] = dydt
             ? (in->day & 0x0F) | (m4 << 7) | (dydt << 6)
             : (bin_to_bcd(in->date) & 0x3F) | (m4 << 7) | (dydt << 6);

    return reg_write(ds3234, 0x07, buf, 4);
}

esp_err_t ds3234_set_alarm2(ds3234_t *ds3234, const ds3234_alarm2_t *in)
{
    uint8_t m1, m2, m3, dydt;
    uint8_t buf[3];

    switch (in->mode) {
    case DS3234_ALARM2_EVERY_MINUTE:
        m1 = 1; m2 = 1; m3 = 1; dydt = 0;
        break;
    case DS3234_ALARM2_MATCH_MIN:
        m1 = 0; m2 = 1; m3 = 1; dydt = 0;
        break;
    case DS3234_ALARM2_MATCH_HR_MIN:
        m1 = 0; m2 = 0; m3 = 1; dydt = 0;
        break;
    case DS3234_ALARM2_MATCH_DAY_HR_MIN:
        m1 = 0; m2 = 0; m3 = 0; dydt = 1;
        break;
    case DS3234_ALARM2_MATCH_DATE_HR_MIN:
        m1 = 0; m2 = 0; m3 = 0; dydt = 0;
        break;
    default:
        return ESP_ERR_INVALID_ARG;
    }

    buf[0] = (bin_to_bcd(in->min) & 0x7F) | (m1 << 7);
    buf[1] = (bin_to_bcd(in->hour) & 0x3F) | (m2 << 7);
    buf[2] = dydt
             ? (in->day & 0x0F) | (m3 << 7) | (dydt << 6)
             : (bin_to_bcd(in->date) & 0x3F) | (m3 << 7) | (dydt << 6);

    return reg_write(ds3234, 0x0B, buf, 3);
}

esp_err_t ds3234_get_alarm_flags(ds3234_t *ds3234, bool *alarm1_fired, bool *alarm2_fired)
{
    uint8_t status;
    esp_err_t err;

    err = reg_read(ds3234, 0x0F, &status, 1);

    if (err != ESP_OK) {
        return err;
    }

    *alarm1_fired = status & 0x01;
    *alarm2_fired = (status >> 1) & 0x01;

    return err;
}

esp_err_t ds3234_clear_alarm_flag(ds3234_t *ds3234, ds3234_alarm_id_t id)
{
    uint8_t status;
    esp_err_t err;

    err = reg_read(ds3234, 0x0F, &status, 1);

    if (err != ESP_OK) {
        return err;
    }

    if (id == DS3234_ALARM_1) {
        status &= ~0x01;
    } else {
        status &= ~0x02;
    }

    return reg_write(ds3234, 0x0F, &status, 1);
}

esp_err_t ds3234_set_sqw_mode(ds3234_t *ds3234, ds3234_output_rate_t rate)
{
    uint8_t ctrl;
    esp_err_t err;

    err = reg_read(ds3234, 0x0E, &ctrl, 1);

    if (err != ESP_OK) {
        return err;
    }

    ctrl &= ~0x1C;

    if (rate == DS3234_INT) {
        ctrl |= (1 << 2);
    } else {
        ctrl |= (rate << 3);
    }

    return reg_write(ds3234, 0x0E, &ctrl, 1);
}

esp_err_t ds3234_enable_32khz_output(ds3234_t *ds3234, bool enable)
{
    uint8_t status;
    esp_err_t err;

    err = reg_read(ds3234, 0x0F, &status, 1);

    if (err != ESP_OK) {
        return err;
    }

    // write-modify bit 3 of status register
    status = enable ? (status | 0x08) : (status & ~0x08);

    return reg_write(ds3234, 0x0F, &status, 1);
}

esp_err_t ds3234_get_oscillator_stop_flag(ds3234_t *ds3234, bool *out)
{
    uint8_t status;
    esp_err_t err;

    err = reg_read(ds3234, 0x0F, &status, 1);

    if (err != ESP_OK) {
        return err;
    }

    *out = (status >> 7) & 0x01;

    return err;
}

esp_err_t ds3234_get_temperature(ds3234_t *ds3234, float *out_celsius)
{
    uint8_t buf[2];
    esp_err_t err;

    err = reg_read(ds3234, 0x11, buf, 2);

    if (err != ESP_OK) {
        return err;
    }

    // cast buf[0] to int so negative temperatures work
    *out_celsius = (int8_t)buf[0] + ((buf[1] >> 6) & 0x03) * 0.25f;
    return err;
}

esp_err_t ds3234_set_aging_offset(ds3234_t *ds3234, int8_t offset)
{
    return reg_write(ds3234, 0x10, (uint8_t *)&offset, 1);
}

esp_err_t ds3234_get_aging_offset(ds3234_t *ds3234, int8_t *out)
{
    return reg_read(ds3234, 0x10, (uint8_t *)out, 1);
}
