/**
 * main.cpp  -  Home Temperature Station
 * Board   : ESP32-S3 N16R8
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

#include "mbed_hal.h"
#include "config.h"
#include "dht11.h"
#include "lcd_i2c.h"

static const char* TAG = "TempStation";

// ── PWM Buzzer ────────────────────────────────────────────────────
#define BUZZER_CHANNEL  LEDC_CHANNEL_0
#define BUZZER_TIMER    LEDC_TIMER_0
#define BUZZER_FREQ_HZ  2000
#define BUZZER_RES      LEDC_TIMER_10_BIT
#define BUZZER_DUTY     512

static void buzzer_init()
{
    ledc_timer_config_t timer{};
    timer.speed_mode      = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = BUZZER_RES;
    timer.timer_num       = BUZZER_TIMER;
    timer.freq_hz         = BUZZER_FREQ_HZ;
    timer.clk_cfg         = LEDC_AUTO_CLK;
    ledc_timer_config(&timer);

    ledc_channel_config_t ch{};
    ch.speed_mode = LEDC_LOW_SPEED_MODE;
    ch.channel    = BUZZER_CHANNEL;
    ch.timer_sel  = BUZZER_TIMER;
    ch.intr_type  = LEDC_INTR_DISABLE;
    ch.gpio_num   = PIN_BUZZER;
    ch.duty       = 0;
    ch.hpoint     = 0;
    ledc_channel_config(&ch);
}

static void buzzer_on()
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, BUZZER_DUTY);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

static void buzzer_off()
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

static void beep(int n, int on_ms = 150, int gap_ms = 150)
{
    for (int i = 0; i < n; i++) {
        buzzer_on();  wait_ms(on_ms);
        buzzer_off(); wait_ms(gap_ms);
    }
}

// ── Peripheraux ───────────────────────────────────────────────────
static DigitalOut* led    = nullptr;
static Dht11*      sensor = nullptr;
static I2C*        i2c    = nullptr;
static LcdI2C*     lcd    = nullptr;

static volatile bool g_alert = false;
static bool          g_hb    = false;
static int           g_read_count = 0;

// ── Ticker LED ────────────────────────────────────────────────────
static void on_tick()
{
    if (g_alert) {
        g_hb = !g_hb;
        led->write(g_hb ? 1 : 0);
    } else {
        led->write(1);
    }
}

// ── Affichage normal ──────────────────────────────────────────────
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

// ── Cycle tic alerte ──────────────────────────────────────────────
static void tic(float t, float h)
{
    char buf[17];

    lcd->setCursor(0, 0);
    snprintf(buf, sizeof(buf), "TEMP:%5.1fC !!  ", (double)t);
    lcd->print(buf);
    lcd->setCursor(0, 1);
    lcd->print("!!  ALERTE  !!  ");

    buzzer_on();  wait_ms(200);
    buzzer_off(); wait_ms(200);

    lcd->setCursor(0, 0);
    snprintf(buf, sizeof(buf), "Temp:%5.1f C    ", (double)t);
    lcd->print(buf);
    lcd->setCursor(0, 1);
    snprintf(buf, sizeof(buf), "Hum: %5.1f %%   ", (double)h);
    lcd->print(buf);

    wait_ms(400);
}

// ── Log organise sur Serial Monitor ──────────────────────────────
static void log_reading(float t, float h, bool alert)
{
    g_read_count++;
    printf("\r\n");
    printf("╔══════════════════════════════╗\r\n");
    printf("║   LECTURE #%-3d               ║\r\n", g_read_count);
    printf("╠══════════════════════════════╣\r\n");
    printf("║  Temperature : %5.1f  C      ║\r\n", (double)t);
    printf("║  Humidite    : %5.1f  %%     ║\r\n", (double)h);
    printf("║  Seuil alerte: %5.1f  C      ║\r\n", (double)TEMP_HIGH_C);
    printf("║  Etat        : %-14s  ║\r\n", alert ? "!!! ALERTE !!!" : "Normal");
    printf("╚══════════════════════════════╝\r\n");
}

static void log_error()
{
    g_read_count++;
    printf("\r\n");
    printf("╔══════════════════════════════╗\r\n");
    printf("║   LECTURE #%-3d               ║\r\n", g_read_count);
    printf("╠══════════════════════════════╣\r\n");
    printf("║  !! ERREUR CAPTEUR DHT11 !!  ║\r\n");
    printf("║  Verifier le cablage GPIO4   ║\r\n");
    printf("╚══════════════════════════════╝\r\n");
}

// ── Tache capteur ─────────────────────────────────────────────────
static void sensor_task(void* /*arg*/)
{
    ESP_LOGI(TAG, "Sensor task started");

    while (true) {
        Dht11Data d = sensor->read();

        if (d.valid) {
            bool alert = (d.temperature > TEMP_HIGH_C);
            log_reading(d.temperature, d.humidity, alert);

            if (alert) {
                g_alert = true;
                int elapsed = 0;
                while (elapsed < POLL_MS) {
                    tic(d.temperature, d.humidity);
                    elapsed += 800;
                }
            } else {
                g_alert = false;
                buzzer_off();
                show(d.temperature, d.humidity);
                wait_ms(POLL_MS);
            }

        } else {
            g_alert = false;
            buzzer_off();
            log_error();
            lcd->setCursor(0, 0);
            lcd->print("Sensor Error!   ");
            lcd->setCursor(0, 1);
            lcd->print("Check DHT11 wir.");
            wait_ms(POLL_MS);
        }
    }
}

// ── Entry point ───────────────────────────────────────────────────
extern "C" void app_main(void)
{
    printf("\r\n");
    printf("╔══════════════════════════════╗\r\n");
    printf("║   HOME TEMPERATURE STATION   ║\r\n");
    printf("║   ESP32-S3 N16R8             ║\r\n");
    printf("║   Seuil alerte : %.1f C      ║\r\n", (double)TEMP_HIGH_C);
    printf("╚══════════════════════════════╝\r\n");

    wait_ms(500);

    buzzer_init();

    led    = new DigitalOut(PIN_LED, 0);
    i2c    = new I2C(PIN_SDA, PIN_SCL, I2C_NUM_0, 100000);
    lcd    = new LcdI2C(*i2c, LCD_ADDR, LCD_COLS, LCD_ROWS);
    sensor = new Dht11(PIN_DHT11);

    lcd->setCursor(1, 0);
    lcd->print("Temp Station");
    lcd->setCursor(2, 1);
    lcd->print("ESP32-S3");

    led->write(1); beep(2, 200, 150);
    led->write(0);

    wait_ms(1500);
    lcd->clear();

    static Ticker ticker;
    ticker.attach_us(on_tick, 250000);

    xTaskCreate(sensor_task, "sensor", 4096, nullptr, 5, nullptr);
}
