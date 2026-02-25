#pragma once
/**
 * mbed_hal.h
 * ─────────────────────────────────────────────────────────────────
 *  Minimal mbed-compatible HAL shims on top of ESP-IDF.
 *  Only the primitives this project actually uses:
 *
 *    wait_us / wait_ms
 *    DigitalOut      – GPIO output  (LED, buzzer)
 *    DigitalInOut    – bidirectional GPIO (DHT11 one-wire)
 *    Timer           – µs elapsed time (DHT11 bit timing)
 *    Ticker          – periodic callback  (heartbeat blink)
 *    I2C             – I2C master, blocking (LCD backpack)
 *
 *  All classes work identically on ESP32-S3 and classic ESP32.
 * ─────────────────────────────────────────────────────────────────
 */

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"          // esp_rom_delay_us
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ── Busy-wait helpers ─────────────────────────────────────────────
static inline void wait_us(uint32_t us) { esp_rom_delay_us(us); }
static inline void wait_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

// ─────────────────────────────────────────────────────────────────
// DigitalOut
// ─────────────────────────────────────────────────────────────────
class DigitalOut {
public:
    explicit DigitalOut(gpio_num_t pin, int init_val = 0) : _pin(pin) {
        gpio_config_t c{};
        c.pin_bit_mask = 1ULL << pin;
        c.mode         = GPIO_MODE_OUTPUT;
        c.pull_up_en   = GPIO_PULLUP_DISABLE;
        c.pull_down_en = GPIO_PULLDOWN_DISABLE;
        c.intr_type    = GPIO_INTR_DISABLE;
        gpio_config(&c);
        write(init_val);
    }
    void write(int v)             { gpio_set_level(_pin, v); }
    int  read()                   { return gpio_get_level(_pin); }
    DigitalOut& operator=(int v)  { write(v); return *this; }
private:
    gpio_num_t _pin;
};

// ─────────────────────────────────────────────────────────────────
// DigitalInOut  – same pin used as output then input (DHT11)
// ─────────────────────────────────────────────────────────────────
class DigitalInOut {
public:
    explicit DigitalInOut(gpio_num_t pin) : _pin(pin) {
        // start as floating input (safe default)
        gpio_reset_pin(_pin);
        gpio_set_direction(_pin, GPIO_MODE_INPUT);
        gpio_set_pull_mode(_pin, GPIO_FLOATING);
    }
    void output() {
        gpio_set_direction(_pin, GPIO_MODE_OUTPUT);
    }
    void input(bool pull_up = false) {
        gpio_set_direction(_pin, GPIO_MODE_INPUT);
        gpio_set_pull_mode(_pin, pull_up ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
    }
    void write(int v)               { gpio_set_level(_pin, v); }
    int  read()                     { return gpio_get_level(_pin); }
    DigitalInOut& operator=(int v)  { write(v); return *this; }
private:
    gpio_num_t _pin;
};

// ─────────────────────────────────────────────────────────────────
// Timer  – microsecond elapsed time using esp_timer (64-bit, ±1 µs)
// ─────────────────────────────────────────────────────────────────
class Timer {
public:
    void    start()     { _t0 = esp_timer_get_time(); _run = true; }
    void    stop()      { _snap = esp_timer_get_time() - _t0; _run = false; }
    void    reset()     { _t0 = esp_timer_get_time(); _snap = 0; }

    int32_t read_us()   {
        return (int32_t)(_run ? esp_timer_get_time() - _t0 : _snap);
    }
    int32_t read_ms()   { return read_us() / 1000; }
    float   read()      { return read_us() / 1e6f; }

private:
    int64_t _t0 = 0, _snap = 0;
    bool    _run = false;
};

// ─────────────────────────────────────────────────────────────────
// Ticker  – periodic callback via esp_timer (ISR-safe, FreeRTOS-free)
// ─────────────────────────────────────────────────────────────────
class Ticker {
public:
    Ticker()  : _h(nullptr), _cb(nullptr) {}
    ~Ticker() { detach(); }

    /** attach(callback, period_seconds) */
    void attach(void (*cb)(), float period_s) {
        attach_us(cb, (uint64_t)(period_s * 1e6f));
    }

    /** attach_us(callback, period_microseconds) */
    void attach_us(void (*cb)(), uint64_t us) {
        detach();
        _cb = cb;
        esp_timer_create_args_t args{};
        args.callback        = _isr;
        args.arg             = this;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name            = "ticker";
        esp_timer_create(&args, &_h);
        esp_timer_start_periodic(_h, us);
    }

    void detach() {
        if (_h) {
            esp_timer_stop(_h);
            esp_timer_delete(_h);
            _h = nullptr;
        }
    }

private:
    static void _isr(void* arg) {
        auto* self = static_cast<Ticker*>(arg);
        if (self->_cb) self->_cb();
    }
    esp_timer_handle_t _h;
    void (*_cb)();
};

// ─────────────────────────────────────────────────────────────────
// I2C  – master, blocking, wraps ESP-IDF i2c_master_*
// ─────────────────────────────────────────────────────────────────
class I2C {
public:
    /**
     * @param sda   SDA GPIO
     * @param scl   SCL GPIO
     * @param port  I2C_NUM_0 or I2C_NUM_1
     * @param hz    bus frequency (default 100 kHz)
     */
    I2C(gpio_num_t sda, gpio_num_t scl,
        i2c_port_t port = I2C_NUM_0, uint32_t hz = 100000)
        : _port(port)
    {
        i2c_config_t c{};
        c.mode             = I2C_MODE_MASTER;
        c.sda_io_num       = sda;
        c.scl_io_num       = scl;
        c.sda_pullup_en    = GPIO_PULLUP_ENABLE;
        c.scl_pullup_en    = GPIO_PULLUP_ENABLE;
        c.master.clk_speed = hz;
        i2c_param_config(port, &c);
        i2c_driver_install(port, I2C_MODE_MASTER, 0, 0, 0);
    }

    ~I2C() { i2c_driver_delete(_port); }

    /** Write bytes to 7-bit address.  Returns 0 on success, -1 on error. */
    int write(uint8_t addr7, const uint8_t* data, size_t len) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (addr7 << 1) | I2C_MASTER_WRITE, true);
        i2c_master_write(cmd, const_cast<uint8_t*>(data), len, true);
        i2c_master_stop(cmd);
        esp_err_t r = i2c_master_cmd_begin(_port, cmd, pdMS_TO_TICKS(50));
        i2c_cmd_link_delete(cmd);
        return (r == ESP_OK) ? 0 : -1;
    }

private:
    i2c_port_t _port;
};
