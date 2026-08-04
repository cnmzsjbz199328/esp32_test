/**
 * bsp_display.h — GC9107 显示屏（已实机标定）
 *
 * 用法：
 *     #include "bsp_display.h"
 *     void setup() { bsp_board_init(); bsp_display_init(); lcd.println("hi"); }
 *
 * 所有几何参数来自 bsp_pins.h，不要在应用代码里重复写 offset/invert。
 */
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "bsp_pins.h"

class BspLGFX : public lgfx::LGFX_Device {
    lgfx::Panel_GC9107 _panel;
    lgfx::Bus_SPI      _bus;
public:
    BspLGFX() {
        {
            auto cfg = _bus.config();
            cfg.spi_host   = BSP_LCD_SPI_HOST;
            cfg.spi_mode   = 0;
            cfg.freq_write = BSP_LCD_SPI_FREQ;
            cfg.pin_sclk   = BSP_LCD_SCLK;
            cfg.pin_mosi   = BSP_LCD_MOSI;
            cfg.pin_miso   = BSP_LCD_MISO;
            cfg.pin_dc     = BSP_LCD_DC;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs        = BSP_LCD_CS;
            cfg.pin_rst       = BSP_LCD_RST;
            cfg.memory_width  = BSP_LCD_MEM_W;
            cfg.memory_height = BSP_LCD_MEM_H;
            cfg.panel_width   = BSP_LCD_W;
            cfg.panel_height  = BSP_LCD_H;
            cfg.offset_x      = BSP_LCD_OFFSET_X;
            cfg.offset_y      = BSP_LCD_OFFSET_Y;
            cfg.invert        = BSP_LCD_INVERT;
            cfg.rgb_order     = BSP_LCD_RGB_ORDER;
            _panel.config(cfg);
        }
        setPanel(&_panel);
    }
};

extern BspLGFX lcd;

/** 初始化显示屏并点亮背光。调用前应先执行 bsp_board_init()。 */
void bsp_display_init(uint8_t rotation = 0);

/**
 * 显示标定图：每条边最外 4 像素为 红→绿→蓝→黄。
 * 判读：看最外侧露出的颜色 → 红=偏移正确、绿=切了1px、蓝=切了2px、黄=切了3px；
 *       出现彩色雪花 = 该方向 offset 过大，写到面板窗口外面去了。
 * 换板 / 升级 LovyanGFX 后用它快速复验。
 */
void bsp_display_calibration_pattern(void);
