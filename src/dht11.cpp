/**
 * dht11.cpp
 * DHT11 driver — mbed style (DigitalInOut + Timer + wait_us/wait_ms).
 *
 * Protocol:
 *  1. Host pulls LOW ≥ 18 ms  → releases HIGH ~30 µs
 *  2. Sensor: 80 µs LOW + 80 µs HIGH  (ACK)
 *  3. 40 bits:  each bit = 50 µs LOW + high pulse
 *       high < 28 µs → bit '0'
 *       high ≥ 40 µs → bit '1'
 *  4. Byte order: [hum_int][hum_dec][tmp_int][tmp_dec][checksum]
 */

#include "dht11.h"
#include "mbed_hal.h"
#include "esp_log.h"
#include "driver/gpio.h"

static const char* TAG = "DHT11";

Dht11::Dht11(int gpio_pin) : _pin(gpio_pin) {}

Dht11Data Dht11::read()
{
    Dht11Data result = { 0.0f, 0.0f, false };
    uint8_t   raw[5] = {};

    DigitalInOut pin(static_cast<gpio_num_t>(_pin));
    Timer t;

    // ── 1. Start pulse ────────────────────────────────────────────
    pin.output();
    pin.write(0);
    wait_ms(20);          // pull LOW ≥ 18 ms

    pin.write(1);
    wait_us(30);

    pin.input(false);     // release → sensor drives now

    // ── 2. Wait for sensor ACK: 80 µs LOW ─────────────────────────
    t.start();
    while (pin.read() == 1)
        if (t.read_us() > 200) { ESP_LOGE(TAG, "No ACK (line stuck HIGH)"); return result; }

    t.reset();
    while (pin.read() == 0)
        if (t.read_us() > 200) { ESP_LOGE(TAG, "No ACK (low80)"); return result; }

    t.reset();
    while (pin.read() == 1)
        if (t.read_us() > 200) { ESP_LOGE(TAG, "No ACK (high80)"); return result; }

    // ── 3. Read 40 bits ───────────────────────────────────────────
    for (int i = 0; i < 40; i++) {
        // 50 µs LOW preamble
        t.reset();
        while (pin.read() == 0)
            if (t.read_us() > 100) { ESP_LOGE(TAG, "Bit %d LOW timeout", i); return result; }

        // measure HIGH pulse width
        t.reset();
        while (pin.read() == 1)
            if (t.read_us() > 100) { ESP_LOGE(TAG, "Bit %d HIGH timeout", i); return result; }

        raw[i / 8] <<= 1;
        if (t.read_us() > 40) raw[i / 8] |= 1;   // ≥40 µs → '1'
    }

    // ── 4. Checksum ───────────────────────────────────────────────
    uint8_t sum = raw[0] + raw[1] + raw[2] + raw[3];
    if ((sum & 0xFF) != raw[4]) {
        ESP_LOGE(TAG, "Checksum fail: calc=0x%02X recv=0x%02X", sum & 0xFF, raw[4]);
        return result;
    }

    result.humidity    = (float)raw[0] + raw[1] * 0.1f;
    result.temperature = (float)raw[2] + raw[3] * 0.1f;
    result.valid       = true;

    ESP_LOGI(TAG, "T=%.1f°C  H=%.1f%%", result.temperature, result.humidity);
    return result;
}
