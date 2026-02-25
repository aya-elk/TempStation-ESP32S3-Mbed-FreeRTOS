#pragma once
#include "mbed_hal.h"
#include <stdint.h>

/**
 * LcdI2C – HD44780 16×2 LCD over PCF8574 I2C backpack (mbed I2C).
 *
 * PCF8574 bit mapping (standard backpack wiring):
 *   P0 → RS   P1 → RW   P2 → EN   P3 → Backlight
 *   P4 → D4   P5 → D5   P6 → D6   P7 → D7
 */
class LcdI2C {
public:
    LcdI2C(I2C& bus, uint8_t addr, uint8_t cols = 16, uint8_t rows = 2);

    void clear();
    void setCursor(uint8_t col, uint8_t row);
    void print(const char* str);
    void print(float val, int decimals = 1);
    void backlight(bool on);

private:
    void _cmd(uint8_t b);
    void _char(uint8_t b);
    void _send(uint8_t b, uint8_t flags);
    void _nibble(uint8_t nib, uint8_t flags);
    void _pulse(uint8_t data);
    void _expander(uint8_t data);

    I2C&    _bus;
    uint8_t _addr, _cols, _rows, _bl;
};
