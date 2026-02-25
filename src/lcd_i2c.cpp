/**
 * lcd_i2c.cpp
 * HD44780 16×2 LCD via PCF8574 I2C backpack — mbed I2C class.
 *
 * PCF8574 pin → LCD signal:
 *   P0 RS  P1 RW  P2 EN  P3 BL  P4 D4  P5 D5  P6 D6  P7 D7
 */

#include "lcd_i2c.h"
#include "mbed_hal.h"
#include <stdio.h>
#include <string.h>

// ── PCF8574 bit masks ─────────────────────────────────────────────
#define RS  0x01
#define RW  0x02
#define EN  0x04
#define BL  0x08
#define D4  0x10
#define D5  0x20
#define D6  0x40
#define D7  0x80

// ── HD44780 commands ──────────────────────────────────────────────
#define CMD_CLEAR      0x01
#define CMD_HOME       0x02
#define CMD_ENTRY      0x06
#define CMD_DISP_ON    0x0C
#define CMD_4BIT_2L    0x28
#define CMD_DDRAM      0x80

static const uint8_t ROW_OFFSET[] = { 0x00, 0x40, 0x14, 0x54 };

// ─────────────────────────────────────────────────────────────────

LcdI2C::LcdI2C(I2C& bus, uint8_t addr, uint8_t cols, uint8_t rows)
    : _bus(bus), _addr(addr), _cols(cols), _rows(rows), _bl(BL)
{
    wait_ms(200);

    _expander(BL);
    wait_ms(10);

    _nibble(0x03, 0); wait_ms(5);
    _nibble(0x03, 0); wait_ms(5);
    _nibble(0x03, 0); wait_ms(5);
    _nibble(0x02, 0); wait_ms(5);

    _cmd(CMD_4BIT_2L); wait_ms(2);
    _cmd(CMD_DISP_ON); wait_ms(2);
    _cmd(CMD_CLEAR);   wait_ms(5);
    _cmd(CMD_ENTRY);   wait_ms(2);
}

void LcdI2C::clear()
{
    _cmd(CMD_CLEAR);
    wait_ms(5);
}

void LcdI2C::setCursor(uint8_t col, uint8_t row)
{
    _cmd(CMD_DDRAM | (col + ROW_OFFSET[row % _rows]));
}

void LcdI2C::print(const char* str)
{
    while (*str) _char((uint8_t)*str++);
}

void LcdI2C::print(float val, int decimals)
{
    char buf[12];
    snprintf(buf, sizeof(buf), "%.*f", decimals, (double)val);
    print(buf);
}

void LcdI2C::backlight(bool on)
{
    _bl = on ? BL : 0x00;
    _expander(_bl);
}

void LcdI2C::_cmd(uint8_t b)  { _send(b, 0);  }
void LcdI2C::_char(uint8_t b) { _send(b, RS); }

void LcdI2C::_send(uint8_t b, uint8_t flags)
{
    _nibble(b >> 4,  flags);
    _nibble(b & 0xF, flags);
}

void LcdI2C::_nibble(uint8_t nib, uint8_t flags)
{
    uint8_t data = _bl | flags
                 | ((nib & 0x1) ? D4 : 0)
                 | ((nib & 0x2) ? D5 : 0)
                 | ((nib & 0x4) ? D6 : 0)
                 | ((nib & 0x8) ? D7 : 0);
    _pulse(data);
}

void LcdI2C::_pulse(uint8_t data)
{
    _expander(data | EN);
    wait_us(2);
    _expander(data & ~EN);
    wait_us(100);
}

void LcdI2C::_expander(uint8_t data)
{
    _bus.write(_addr, &data, 1);
}
