# Home Temperature Station
**ESP32-S3 N16R8 · ESP-IDF · PlatformIO · mbed-style HAL**

---

## Wiring

```
ESP32-S3 DevKitC-1          Component
─────────────────────────────────────────────
GPIO 4           ──────────  DHT11  DATA
3V3              ──────────  DHT11  VCC
GND              ──────────  DHT11  GND
                             (10 kΩ pull-up between DATA and VCC)

GPIO 8  (SDA)    ──────────  LCD PCF8574  SDA
GPIO 9  (SCL)    ──────────  LCD PCF8574  SCL
3V3              ──────────  LCD VCC
GND              ──────────  LCD GND

GPIO 2           ──220Ω──   LED anode  →  GND

GPIO 1           ──────────  Buzzer +  (active, 3.3 V)
GND              ──────────  Buzzer −
```

> **LCD I2C address**: default `0x27`.
> If the display stays blank, change `LCD_ADDR` to `0x3F` in `include/config.h`.

> **ESP32-S3 note**: GPIOs 19–20 are USB, 26–32 are used by OPI PSRAM.
> Avoid these for user peripherals.

---

## Project layout

```
temp_station_s3/
├── platformio.ini          ← board=esp32-s3-devkitc-1, framework=espidf
├── CMakeLists.txt
├── sdkconfig.defaults      ← 16 MB flash, OPI PSRAM, 240 MHz
├── README.md
├── include/
│   ├── config.h            ← ★ edit pins & thresholds here
│   ├── mbed_hal.h          ← HAL shims (only what we need)
│   ├── dht11.h
│   └── lcd_i2c.h
└── src/
    ├── CMakeLists.txt
    ├── main.cpp            ← mbed-style application
    ├── dht11.cpp           ← DHT11 driver  (DigitalInOut + Timer)
    └── lcd_i2c.cpp         ← HD44780 16×2 over PCF8574 (I2C)
```

---

## mbed HAL provided (`include/mbed_hal.h`)

| Class / helper | What it wraps |
|----------------|---------------|
| `wait_us(n)` | `esp_rom_delay_us` |
| `wait_ms(n)` | `vTaskDelay` |
| `DigitalOut` | `gpio_config` + `gpio_set_level` |
| `DigitalInOut` | `gpio_set_direction` (switches at runtime) |
| `Timer` | `esp_timer_get_time()` – µs resolution |
| `Ticker` | `esp_timer` periodic callback |
| `I2C` | `i2c_master_cmd_begin` |

---

## Behaviour

| Condition | LED | Buzzer | LCD row 0 |
|-----------|-----|--------|-----------|
| Normal | Blinks 1 Hz | Silent | `Temp: XX.X C` |
| Temp > 30 °C | Solid | 3 beeps | `TEMP HIGH! XX.XC` |
| Temp < 10 °C | Solid | 3 beeps | `TEMP LOW!  XX.XC` |
| Humidity > 80 % | Solid | 2 beeps | `HUM HIGH!  XX%` |
| Sensor error | Blinks | 1 short | `Sensor Error!` |

---

## Build & Flash

```bash
# Build
pio run

# Flash  (add --upload-port /dev/ttyUSB0 if auto-detect fails)
pio run -t upload

# Monitor
pio device monitor --baud 115200
```

---

## Configuration (`include/config.h`)

```c
#define PIN_DHT11    GPIO_NUM_4
#define PIN_SDA      GPIO_NUM_8
#define PIN_SCL      GPIO_NUM_9
#define PIN_LED      GPIO_NUM_2
#define PIN_BUZZER   GPIO_NUM_1

#define LCD_ADDR     0x27   // or 0x3F

#define TEMP_HIGH_C  30.0f
#define TEMP_LOW_C   10.0f
#define HUM_HIGH_PCT 80.0f
#define POLL_MS      2000
```
