#pragma once
#include <Arduino.h>

/* TF 卡槽：**SD_MMC 4-bit (SDIO)，不是 SPI**（bsp_pins.h IO13~IO18）。
 * 官方文档把它写成 SPI，照着写怎么都初始化不了 —— 这块板就是在这件事上栽过的原板，
 * touch_lcd_154/sdcard.h 的那条警告出处即此。
 *
 * 六个引脚均为 [OK]：commit 20fd930 起实测 SDHC 32GB 挂载成功。
 *
 * 本接口是 v0.10.0 从 selftest.cpp 里原样抽出来的，**行为与抽出前逐字相同**。
 * 抽出的理由是 bsp_caps.h 的 BSP_HAS_SDCARD=1 —— 按 VERSIONING.md §2.1，
 * 置 1 表示「有此外设**且** bsp_* 接口已实现」，而在此之前本板只有裸 SD_MMC 调用，
 * 没有任何 bsp_sd_*。检出者是 check_status_sync.py 的 R6。
 */

/* init 的两种失败必须分得开：引脚配不上是**接线/配置错**（自检报 FAIL），
 * 挂不上多半只是没插卡（自检报 WARN）。抽取前 selftest.cpp 就是这么分的，
 * 用 bool 会把这两者压成一个，所以这里返回枚举而不是 bool
 * —— 这也是本板与 touch_lcd_154 同名接口签名不同的唯一原因。 */
typedef enum {
    BSP_SD_OK = 0,
    BSP_SD_ERR_PINS,     /* SD_MMC.setPins 失败：引脚不可用于 SDMMC 外设 */
    BSP_SD_ERR_MOUNT,    /* begin 失败：未插卡 / 非 FAT / 接触不良 */
} bsp_sd_status_t;

bsp_sd_status_t bsp_sd_init(void);
void            bsp_sd_deinit(void);
bool            bsp_sd_ready(void);
uint64_t        bsp_sd_size_mb(void);   /* 未挂载时为 0 */

/* ⚠️ 与 touch_lcd_154 的同名接口相比，本板**故意少三样**，见 CHANGELOG v0.10.0：
 *   - 没有 bsp_sd_type()
 *   - init 里没有 CARD_NONE 兜底（挂上空壳时本板仍会报 PASS 0 MB）
 *   - 没有 bsp_sd_rw_check()（cardSize() 只证明卡认出来了，证明不了四根数据线都通）
 * 三样都是真实的改进，但都会改变本板已实机验证过的自检行为，
 * 而本次是纯抽取重构。要补就单独一版、连实机回归一起做。 */
