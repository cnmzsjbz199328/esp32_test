#include "sdcard.h"
#include <SD_MMC.h>
#include "bsp_pins.h"

static bool s_ready = false;

bsp_sd_status_t bsp_sd_init(void)
{
    if (s_ready) return BSP_SD_OK;

    if (!SD_MMC.setPins(BSP_PIN_SD_CLK, BSP_PIN_SD_CMD,
                        BSP_PIN_SD_D0, BSP_PIN_SD_D1,
                        BSP_PIN_SD_D2, BSP_PIN_SD_D3)) {
        return BSP_SD_ERR_PINS;
    }

    /* 三个参数与 Arduino 的默认值逐一相同（"/sdcard", mode1bit=false,
     * format_if_empty=false），写出来只是为了不吃默认值 —— 尤其是第三个：
     * 挂不上时把用户卡格式化掉，是这段代码能造成的最大伤害，
     * 而它与「没插卡」只差一个参数。抽取前这里是无参 begin()，行为不变。 */
    if (!SD_MMC.begin("/sdcard", false, false)) {
        return BSP_SD_ERR_MOUNT;
    }

    s_ready = true;
    return BSP_SD_OK;
}

void bsp_sd_deinit(void)
{
    if (!s_ready) return;
    SD_MMC.end();
    s_ready = false;
}

bool bsp_sd_ready(void)
{
    return s_ready;
}

uint64_t bsp_sd_size_mb(void)
{
    return s_ready ? SD_MMC.cardSize() / 1048576ULL : 0;
}
