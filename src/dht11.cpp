/**
 * dht11.cpp
 * DHT11 driver — mbed style.
 * GPIO configure UNE SEULE FOIS dans le constructeur.
 * Pas de DigitalInOut recrée à chaque read() → timing stable.
 */

#include "dht11.h"
#include "mbed_hal.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char* TAG = "DHT11";

// ── Constructeur : configure GPIO une seule fois ──────────────────
Dht11::Dht11(int gpio_pin) : _pin(gpio_pin)
{
    gpio_config_t c{};
    c.pin_bit_mask = 1ULL << gpio_pin;
    c.mode         = GPIO_MODE_INPUT_OUTPUT_OD;  // open-drain bidirectionnel
    c.pull_up_en   = GPIO_PULLUP_ENABLE;
    c.pull_down_en = GPIO_PULLDOWN_DISABLE;
    c.intr_type    = GPIO_INTR_DISABLE;
    gpio_config(&c);
    gpio_set_level((gpio_num_t)_pin, 1);  // idle HIGH
    wait_ms(1000);  // stabilisation DHT11 apres mise sous tension
}

// ── Lecture ───────────────────────────────────────────────────────
Dht11Data Dht11::read()
{
    Dht11Data  result = { 0.0f, 0.0f, false };
    uint8_t    raw[5] = {};
    gpio_num_t pin    = (gpio_num_t)_pin;
    Timer t;

    // 1. Signal de depart : pull LOW 20 ms
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_set_level(pin, 0);
    wait_ms(20);
    gpio_set_level(pin, 1);
    wait_us(30);
    gpio_set_direction(pin, GPIO_MODE_INPUT);

    // 2. ACK du DHT11 : 80 us LOW + 80 us HIGH
    t.start();
    while (gpio_get_level(pin) == 1)
        if (t.read_us() > 200) { ESP_LOGE(TAG, "No ACK (stuck HIGH)"); return result; }

    t.reset();
    while (gpio_get_level(pin) == 0)
        if (t.read_us() > 200) { ESP_LOGE(TAG, "No ACK (low80)"); return result; }

    t.reset();
    while (gpio_get_level(pin) == 1)
        if (t.read_us() > 200) { ESP_LOGE(TAG, "No ACK (high80)"); return result; }

    // 3. Lecture 40 bits
    for (int i = 0; i < 40; i++) {
        // 50 us LOW preamble
        t.reset();
        while (gpio_get_level(pin) == 0)
            if (t.read_us() > 100) { ESP_LOGE(TAG, "Bit %d LOW timeout", i); return result; }

        // Mesure duree HIGH : <28 us = '0',  >=40 us = '1'
        t.reset();
        while (gpio_get_level(pin) == 1)
            if (t.read_us() > 100) { ESP_LOGE(TAG, "Bit %d HIGH timeout", i); return result; }

        raw[i / 8] <<= 1;
        if (t.read_us() >= 40) raw[i / 8] |= 1;
    }

    // Repasse idle HIGH
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_set_level(pin, 1);

    // 4. Checksum
    uint8_t sum = raw[0] + raw[1] + raw[2] + raw[3];
    if ((sum & 0xFF) != raw[4]) {
        ESP_LOGE(TAG, "Checksum fail: calc=0x%02X recv=0x%02X", sum & 0xFF, raw[4]);
        return result;
    }

    result.humidity    = (float)raw[0];  // DHT11 : partie entiere uniquement
    result.temperature = (float)raw[2];
    result.valid       = true;

    ESP_LOGI(TAG, "T=%.0fC  H=%.0f%%", result.temperature, result.humidity);
    return result;
}
