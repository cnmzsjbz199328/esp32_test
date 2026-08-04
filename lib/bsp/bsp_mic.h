/**
 * bsp_mic.h — ES7210 麦克风录音
 *
 * 寄存器序列移植自 Espressif esp_codec_dev 的 es7210.c（esp-adf 仓库，
 * Apache-2.0），只保留初始化路径，改为 Arduino Wire 直接读写。
 *
 * 硬件约束（重要）：
 *   ES7210 与 ES8311 共用 MCLK/BCLK/LRCK（GPIO 8/9/10），
 *   因此录音和放音必须跑在**同一个 I2S 端口的全双工模式**上，
 *   不能各占一个端口。I2S 的安装由 bsp_audio_init() 统一负责，
 *   所以 bsp_mic_init() 之前必须先调用 bsp_audio_init()。
 *
 * 当前实现：MIC1 + MIC2 两路，标准 I2S 立体声 16bit。
 *   ES7210 在 3 路及以上时会切到 TDM 模式，需要另配 I2S TDM 时隙；
 *   两路够验证硬件通路，四路留作后续扩展。
 */
#pragma once

#include <Arduino.h>
#include "bsp_pins.h"

/**
 * 初始化 ES7210（从机模式，MIC1+MIC2，16bit 标准 I2S）。
 * @param gain_db 麦克风增益，0~42 dB，步进 3dB。默认 30dB（官方默认值）
 * @return true 成功；false 表示 I2C 无应答或 bsp_audio_init() 没先调用
 */
bool bsp_mic_init(uint8_t gain_db = 30);

/** 麦克风是否已就绪。 */
bool bsp_mic_ready(void);

/**
 * 读取 PCM。返回实际读到的**单声道样点数**（内部已把立体声取左声道）。
 * 阻塞直到读满或超时。
 */
size_t bsp_mic_read(int16_t* out, size_t max_samples, uint32_t timeout_ms = 100);

/**
 * 采样一小段并返回峰值电平 0~32767。
 * 用于电平表/自检：对着麦克风说话时数值应明显跳动。
 */
uint16_t bsp_mic_peak_level(void);
