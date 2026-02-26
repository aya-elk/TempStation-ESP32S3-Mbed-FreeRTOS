#pragma once

#include "driver/gpio.h"

// ── GPIO Pins ────────────────────────────────────────────────────
#define PIN_DHT11    GPIO_NUM_4
#define PIN_SDA      GPIO_NUM_8
#define PIN_SCL      GPIO_NUM_9
#define PIN_LED      GPIO_NUM_2
#define PIN_BUZZER   GPIO_NUM_15  // GPIO15 : libre sur ESP32-S3 N16R8

// ── LCD ──────────────────────────────────────────────────────────
#define LCD_ADDR     0x27
#define LCD_COLS     16
#define LCD_ROWS     2

// ── Alert thresholds ─────────────────────────────────────────────
#define TEMP_HIGH_C  23.0f
#define TEMP_LOW_C   0.0f
#define HUM_HIGH_PCT 80.0f

// ── Timing ───────────────────────────────────────────────────────
#define POLL_MS      2000
