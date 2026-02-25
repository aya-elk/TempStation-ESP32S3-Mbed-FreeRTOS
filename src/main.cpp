/**
 * main.cpp  -  Home Temperature Station
 * Board   : ESP32-S3 N16R8
 * HAL     : mbed-style (mbed_hal.h)
 *
 * Comportement :
 *   - Affiche Temp + Humidite sur LCD toutes les 2 s
 *   - LED clignote 1 Hz (heartbeat normal)
 *   - Si Temp > TEMP_HIGH_C  → LED fixe + buzzer 3 bips + LCD alerte
 *   - Si Hum  > HUM_HIGH_PCT → LED fixe + buzzer 2 bips + LCD alerte
 *   - Erreur capteur         → LCD "Sensor Error" + 1 bip court
 *   - Retour normal          → LED reprend clignotement
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"

#include "mbed_hal.h"
#include "config.h"
#include "dht11.h"
#include "lcd_i2c.h"

static const char* TAG = "TempStation";

// ── Peripheraux ───────────────────────────────────────────────────
static DigitalOut led   (PIN_LED,    0);
static DigitalOut buzzer(PIN_BUZZER, 0);
static Dht11      sensor(PIN_DHT11);

static I2C*    i2c_bus = nullptr;
static LcdI2C* lcd     = nullptr;

// ── Heartbeat Ticker ──────────────────────────────────────────────
static volatile bool g_alert = false;
static bool          g_hb    = false;

static void on_tick()
{
    if (!g_alert) {
        g_hb = !g_hb;
        led.write(g_hb ? 1 : 0);
    }
}

// ── Buzzer N bips ─────────────────────────────────────────────────
static void beep(int n, int on_ms = 150, int gap_ms = 150)
{
    for (int i = 0; i < n; i++) {
        buzzer = 1;
        wait_ms(on_ms);
        buzzer = 0;
        wait_ms(gap_ms);
    }
}

// ── Alerte : LED fixe + bips + message LCD ───────────────────────
static void trigger_alert(const char* line0, const char* line1, int beeps)
{
    g_alert = true;
    led     = 1;
    buzzer  = 0;

    lcd->setCursor(0, 0);
    lcd->print(line0);
    lcd->setCursor(0, 1);
    lcd->print(line1);

    beep(beeps);
    ESP_LOGW(TAG, "ALERT: %s", line0);
}

// ── Retour etat normal ────────────────────────────────────────────
static void clear_alert()
{
    g_alert = false;
    buzzer  = 0;
    // LED reprend le clignotement via Ticker
}

// ── Affichage lecture normale ─────────────────────────────────────
static void show(float t, float h)
{
    char buf[17];

    lcd->setCursor(0, 0);
    snprintf(buf, sizeof(buf), "Temp:%5.1f C    ", (double)t);
    lcd->print(buf);

    lcd->setCursor(0, 1);
    snprintf(buf, sizeof(buf), "Hum: %5.1f %%   ", (double)h);
    lcd->print(buf);
}

// ── Tache capteur ─────────────────────────────────────────────────
static void sensor_task(void* /*arg*/)
{
    ESP_LOGI(TAG, "Sensor task started");

    while (true) {
        Dht11Data d = sensor.read();

        if (d.valid) {
            ESP_LOGI(TAG, "T=%.0fC  H=%.0f%%", d.temperature, d.humidity);

            if (d.temperature > TEMP_HIGH_C) {
                char l0[17], l1[17];
                snprintf(l0, sizeof(l0), "TEMP:%.0fC HIGH! ", (double)d.temperature);
                snprintf(l1, sizeof(l1), "!!  ALERTE  !!  ");
                trigger_alert(l0, l1, 3);

            } else if (d.humidity > HUM_HIGH_PCT) {
                char l0[17], l1[17];
                snprintf(l0, sizeof(l0), "HUM:%.0f%% HIGH! ", (double)d.humidity);
                snprintf(l1, sizeof(l1), "!!  ALERTE  !!  ");
                trigger_alert(l0, l1, 2);

            } else {
                clear_alert();
                show(d.temperature, d.humidity);
            }

        } else {
            clear_alert();
            lcd->setCursor(0, 0);
            lcd->print("Sensor Error!   ");
            lcd->setCursor(0, 1);
            lcd->print("Check DHT11 wir.");
            beep(1, 80, 0);
            ESP_LOGE(TAG, "DHT11 read failed");
        }

        wait_ms(POLL_MS);
    }
}

// ── Entry point ───────────────────────────────────────────────────
extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "=== Home Temperature Station (ESP32-S3 N16R8) ===");

    // Laisser l'alim se stabiliser
    wait_ms(500);

    // Init I2C + LCD
    i2c_bus = new I2C(PIN_SDA, PIN_SCL, I2C_NUM_0, 100000);
    lcd     = new LcdI2C(*i2c_bus, LCD_ADDR, LCD_COLS, LCD_ROWS);

    // Ecran de bienvenue
    lcd->setCursor(1, 0);
    lcd->print("Temp Station");
    lcd->setCursor(2, 1);
    lcd->print("ESP32-S3");

    // Test LED + Buzzer au boot pour confirmer qu'ils marchent
    led = 1; buzzer = 1; wait_ms(300);
    led = 0; buzzer = 0; wait_ms(200);
    led = 1; buzzer = 1; wait_ms(300);
    led = 0; buzzer = 0;

    wait_ms(1500);
    lcd->clear();

    // Heartbeat LED 1 Hz via Ticker
    static Ticker heartbeat;
    heartbeat.attach(on_tick, 1.0f);

    // Lancer tache capteur
    xTaskCreate(sensor_task, "sensor", 4096, nullptr, 5, nullptr);
}
