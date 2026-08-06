#include "sdcard.h"
#include <SD_MMC.h>
#include "bsp_pins.h"

static bool s_ready = false;

bool bsp_sd_init(void)
{
    if (s_ready) return true;

    if (!SD_MMC.setPins(BSP_PIN_SD_CLK, BSP_PIN_SD_CMD,
                        BSP_PIN_SD_D0, BSP_PIN_SD_D1,
                        BSP_PIN_SD_D2, BSP_PIN_SD_D3)) {
        Serial.println("[sd] setPins 失败（引脚不可用于 SDMMC 外设）");
        return false;
    }

    /* 默认 4-bit。失败最常见的原因是没插卡，其次才是引脚错 ——
     * 两者在这一层分不开，所以调用方（自检）把 false 报成 WARN 而不是 FAIL。 */
    if (!SD_MMC.begin()) {
        Serial.println("[sd] begin 失败（未插卡？引脚错？）");
        return false;
    }

    s_ready = true;
    return true;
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

const char* bsp_sd_type(void)
{
    if (!s_ready) return "-";
    switch (SD_MMC.cardType()) {
        case CARD_MMC:  return "MMC";
        case CARD_SD:   return "SDSC";
        case CARD_SDHC: return "SDHC";
        case CARD_NONE: return "NONE";
        default:        return "UNKNOWN";
    }
}

bool bsp_sd_rw_check(void)
{
    if (!s_ready) return false;

    static const char* kPath = "/bsp_selftest.txt";
    static const char* kText = "touch_lcd_154 selftest";

    File f = SD_MMC.open(kPath, FILE_WRITE);
    if (!f) return false;
    const size_t written = f.print(kText);
    f.close();
    if (written != strlen(kText)) return false;

    f = SD_MMC.open(kPath, FILE_READ);
    if (!f) return false;
    char buf[40] = { 0 };
    const size_t got = f.readBytes(buf, sizeof(buf) - 1);
    f.close();

    /* 读回内容必须逐字节相同。只比长度的话，四根数据线错位这类故障
     * 会读出等长的垃圾并被判成通过。 */
    const bool ok = (got == strlen(kText)) && (strcmp(buf, kText) == 0);
    SD_MMC.remove(kPath);
    return ok;
}
