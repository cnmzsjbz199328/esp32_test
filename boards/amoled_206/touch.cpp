#include "touch.h"

#include <Wire.h>
#include "bsp.h"
#include "bsp_pins.h"

#define FT3X68_REG_GESTURE      0xD3
#define FT3X68_REG_FINGERNUM    0x02
#define FT3X68_REG_X1H          0x03
#define FT3X68_REG_POWER_MODE   0xA5
#define FT3X68_REG_DEVICE_ID    0xA0

static bool    s_ready = false;
static uint8_t s_device_id = 0xFF;

void bsp_touch_draw_point(uint16_t x, uint16_t y);

static void ft3168_reset(void)
{
    pinMode(BSP_PIN_TOUCH_INT, INPUT_PULLUP);
    pinMode(BSP_PIN_TOUCH_RST, OUTPUT);
    digitalWrite(BSP_PIN_TOUCH_RST, HIGH);
    delay(1);
    digitalWrite(BSP_PIN_TOUCH_RST, LOW);
    delay(20);
    digitalWrite(BSP_PIN_TOUCH_RST, HIGH);
    delay(50);
}

static bool reg_read(uint8_t reg, uint8_t* buf, size_t len)
{
    Wire.beginTransmission(BSP_TOUCH_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)BSP_TOUCH_I2C_ADDR, (int)len) != (int)len) return false;
    for (size_t i = 0; i < len; i++) buf[i] = Wire.read();
    return true;
}

static bool reg_write(uint8_t reg, uint8_t val)
{
    Wire.beginTransmission(BSP_TOUCH_I2C_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
}

bool bsp_touch_init(void)
{
    s_ready = false;
    s_device_id = 0xFF;

    ft3168_reset();
    Wire.begin(BSP_PIN_I2C_SDA, BSP_PIN_I2C_SCL, BSP_I2C_FREQ);

    if (!reg_read(FT3X68_REG_DEVICE_ID, &s_device_id, 1)) {
        Serial.printf("[touch] FT3168 @0x%02X device id read failed\n", BSP_TOUCH_I2C_ADDR);
        return false;
    }

    if (!reg_write(FT3X68_REG_POWER_MODE, 0x01)) {
        Serial.printf("[touch] FT3168 @0x%02X power mode write failed\n", BSP_TOUCH_I2C_ADDR);
        return false;
    }
    delay(20);

    uint8_t raw[7] = {0};
    if (!bsp_touch_raw(raw)) {
        Serial.printf("[touch] FT3168 @0x%02X raw read failed\n", BSP_TOUCH_I2C_ADDR);
        return false;
    }

    s_ready = true;
    Serial.printf("[touch] FT3168 ready: id=%02X n=%u int=%d\n",
                  s_device_id, raw[0] & 0x0F, digitalRead(BSP_PIN_TOUCH_INT));
    return true;
}

bool bsp_touch_ready(void)
{
    return s_ready;
}

uint8_t bsp_touch_device_id(void)
{
    return s_device_id;
}

bool bsp_touch_raw(uint8_t out[7])
{
    if (!out) return false;
    uint8_t b[6] = {0};
    if (!reg_read(FT3X68_REG_FINGERNUM, b, sizeof(b))) return false;

    out[0] = b[0];
    out[1] = b[1];
    out[2] = b[2];
    out[3] = b[3];
    out[4] = b[4];
    out[5] = b[5];
    out[6] = 0;
    reg_read(FT3X68_REG_GESTURE, &out[6], 1);
    return true;
}

bool bsp_touch_read(bsp_touch_point_t* p)
{
    if (p) {
        p->down = false;
        p->x = 0;
        p->y = 0;
        p->gesture = 0;
        p->points = 0;
        p->event = 0;
    }
    if (!s_ready) return false;

    uint8_t r[7] = {0};
    if (!bsp_touch_raw(r)) return false;

    const uint8_t points = r[0] & 0x0F;
    const uint8_t event = (r[1] >> 6) & 0x03;
    const uint16_t x = (uint16_t)(((r[1] & 0x0F) << 8) | r[2]);
    const uint16_t y = (uint16_t)(((r[3] & 0x0F) << 8) | r[4]);
    const bool down = points > 0 && points <= 2 && x < 410 && y < 502;

    if (p) {
        p->points = points;
        p->event = event;
        p->x = x;
        p->y = y;
        p->gesture = r[6];
        p->down = down;
    }
    return down;
}

const char* bsp_touch_gesture_name(uint8_t g)
{
    switch (g) {
        case 0x00: return "none";
        case 0x20: return "left";
        case 0x21: return "right";
        case 0x22: return "up";
        case 0x23: return "down";
        case 0x24: return "dbl";
        default:   return "?";
    }
}

void bsp_touch_monitor(void)
{
    static uint32_t last = 0;
    static bool was_down = false;

    if (!s_ready) return;
    if (millis() - last < 20) return;
    last = millis();

    bsp_touch_point_t p;
    const bool down = bsp_touch_read(&p);
    if (down) {
        bsp_touch_draw_point(p.x, p.y);
        bsp_ui_status(BSP_UI_STATUS_LINE + 1, "TP %3u,%3u n%u g%02X i%d",
                      p.x, p.y, p.points, p.gesture, digitalRead(BSP_PIN_TOUCH_INT));
    }

    if (down != was_down) {
        was_down = down;
        Serial.printf("[tp] %-4s x=%3u y=%3u n=%u g=%s int=%d\n",
                      down ? "DOWN" : "UP", p.x, p.y, p.points,
                      bsp_touch_gesture_name(p.gesture), digitalRead(BSP_PIN_TOUCH_INT));
    }
}
