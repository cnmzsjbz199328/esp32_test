#include "bsp_display.h"
#include "bsp_board.h"

BspLGFX lcd;

void bsp_display_init(uint8_t rotation)
{
    bsp_backlight(true);
    lcd.init();
    lcd.setRotation(rotation);
    lcd.fillScreen(TFT_BLACK);
}

void bsp_display_calibration_pattern(void)
{
    static const uint16_t ruler[4] = { TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW };

    lcd.fillScreen(TFT_BLACK);

    const int w = lcd.width();
    const int h = lcd.height();
    const int len = w - 48;   // 边中段长度，避开四角互相干扰

    for (int i = 0; i < 4; i++) {
        lcd.drawFastHLine(24,         i, len, ruler[i]);  // 上
        lcd.drawFastHLine(24, h - 1 - i, len, ruler[i]);  // 下
        lcd.drawFastVLine(i,         24, len, ruler[i]);  // 左
        lcd.drawFastVLine(w - 1 - i, 24, len, ruler[i]);  // 右
    }

    lcd.fillRect(8, 8, 10, 10, TFT_WHITE);                // 左上方向标记
    lcd.drawFastHLine(0, h / 2, w, TFT_WHITE);            // 中心十字
    lcd.drawFastVLine(w / 2, 0, h, TFT_WHITE);
}
