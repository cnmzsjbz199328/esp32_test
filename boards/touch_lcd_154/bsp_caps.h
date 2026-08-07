#pragma once

#define BSP_BOARD_ID            "touch_lcd_154"
#define BSP_BOARD_NAME          "Waveshare ESP32-S3-Touch-LCD-1.54"
// v0.3.0 实机自检确认：Flash 16.0MB、PSRAM 8.0MB，与 wiki 一致。
// v0.1.0 此处写的 "ESP32-S3-PICO-1-N8R8"（8MB Flash）无来源且与实机不符，已撤回。
#define BSP_BOARD_MODULE        "ESP32-S3R8 (16MB Flash / 8MB PSRAM)"

#define BSP_BOARD_VER_MAJOR     0
// 版本号在这里跳过 0.14.0 又落到 0.17.0，两处都是有意的：
//   v0.14.0 触摸（BSP_HAS_TOUCH 0→1）与 v0.15.0/v0.16.0 姿态是**两条并行开发线**，
//   先落地的先用小号以避免同号异物；姿态线因此从 0.13.0 直接跳到 0.15.0。
//   v0.17.0 是两条线合并本身 —— 合并产生了一个**双方都没跑过的固件**：
//   触摸那轮跑的是 12 项（无 IMU），姿态那轮跑的也是 12 项（无 Touch/TpInt），
//   合并后是 13 项。三份固件互不相同，前两份的日志都不是这一份的证据。
//   v0.18.0 加重力小球判读工具（BSP_DEMO_GRAVITY），自检项数不变，仍是 13 项。
// ⚠️ 自检结果自 v0.17.0 起**未经实机回归**，见 CHANGELOG [0.17.0]/[0.18.0]
//    与 BOARD_MATRIX 验证列。
// v0.19.0：新增 ImuInt 自检项（13→14 项），IMU_INT(IO6) 首次被驱动，
//    结论是否定的（五轮零沿），已实机回归，基线为 10 PASS / 4 WARN / 0 FAIL。
// v0.20.0：新增阶段 2 判读台（BSP_DEMO_BENCH）。**自检项数不变，仍是 14 项**，
//    判读台不参与自检、不影响基线日志，因此 BSP_UI_STATUS_LINE 不动。
// v0.21.0：共享层 test_psram() 由「报容量」升级为「读写比对」，
//    本板自检文案随之变化（PSRAM 行多出 rw<N>KB OK），项数不变仍是 14 项。
//    改的是 lib/bsp_core，五块板共用 —— 但只有本板与 lcd_085、geek 调用它。
// v0.21.1：判读台把人机提示同步显示到 LCD；判据与自检项数不变。
// v0.21.2：判读台回放显式打开 PA_CTRL；临时打开 BENCH_ONLY，跳过已验基线项，专注跑阶段 2。
// v0.21.3：BENCH_ONLY 下改为屏幕 5 按钮入口；串口单字符仍保留为备份。
// v0.21.4：按钮改为 5 个满宽横条，并打印触点坐标，避免右列/底部命中不可靠。
// v0.21.5：触摸菜单改为整屏 y 分段无缝命中，点中后给绿色框反馈。
// v0.21.6：GEST/GYRO 增加运行中 LCD 反馈，避免看起来像没反应。
// v0.21.7：阶段 2 菜单移除已通过的 REC/BL，只保留未收口项。
// v0.21.8：GEST 显示目标码命中表，GYRO 实时显示三轴积分角度。
// v0.22.0：阶段 2 实机判读收口；恢复正常自检固件，BENCH_ONLY 关回 0。
#define BSP_BOARD_VER_MINOR     22
#define BSP_BOARD_VER_PATCH     0

#define BSP_BOARD_API_MAJOR     1
#define BSP_BOARD_MATURITY      "draft"

#define BSP_HAS_DISPLAY         1
#define BSP_HAS_BACKLIGHT       1
#define BSP_UI_REALTIME         1
// v0.14.0 由 0 置 1：touch.cpp 实现了 bsp_touch_init/ready/read/chip_ids/
// int_pulse_test 五个接口，「有此外设**且 bsp_* 接口已实现**」两个条件都满足
// （VERSIONING.md §2.1）。这正是 v0.4.0 起 SOURCES.md §4.5 预告的那次 MINOR ①。
// ⚠️ 置 1 只声称「能用」，不声称「验过」。ChipID@0xA7 仍**没有期望值可判**
//    （寄存器声明书没印），所以自检 Touch 项恒为 WARN —— 与 ES7210/QMI8658 同类。
#define BSP_HAS_TOUCH           1
// v0.9.0 由 0 置 1：audio.cpp / mic.cpp / sdcard.cpp 三套接口已实现。
// 与 BSP_HAS_BATTERY 同一个判据 —— draft 阶段只要求「有外设 + 接口已实现」。
// v0.13.0 实机验证全部通过：**能出声**（听见 1kHz）、**能录音**（电平条随说话起伏）、
//    **能读卡**（6 次冷启动全部 SDHC 29818MB rwOK）。IO7~IO18 十二根线已全部转 [OK]。
//    录音是单独验的 —— 放音那五根线一点都证不到 DIN，两组线不同判据也必须不同。
#define BSP_HAS_AUDIO_OUT       1
#define BSP_HAS_AUDIO_IN        1
#define BSP_HAS_RGB_LED         0
#define BSP_HAS_SDCARD          1
// v0.8.0 由 0 置 1：官方表给出 IO1/2/3，且 bsp_battery_mv/level/charge_raw
// 与 bsp_power_off 均已实现。draft 阶段能力宏只要求「有外设+接口已实现」，
// 实机验证是 verified 的准入条件（VERSIONING.md §4），本板尚未满足。
// v0.13.0：BAT_EN(IO2) 锁存实机证实（拔掉 USB 板子继续跑），BAT_ADC(IO1) 转 [OK]。
// ⚠️ 但 BSP_HAS_BATTERY 仍挡着 verified：BSP_BAT_ADC_RATIO 还是 [REF]（缺万用表）、
//    BSP_PIN_CHARGE_STAT(IO3) 还是 [DOC]（满电时恒报 chg1，无法证伪）。
//    这是本板距离 v1.0.0/verified 的**唯一**缺口，见 hardware_config.md 表下那段。
#define BSP_HAS_BATTERY         1
#define BSP_HAS_PWR_LATCH       1
// v0.15.0 由无到有：imu.cpp 实现了 bsp_imu_init/ready/read/chip_ids/accel_mg，
// 「有此外设**且 bsp_* 接口已实现**」两条都满足（VERSIONING.md §2.1）。
// ⚠️ 与其它能力宏不同，这一颗**连能力宏本身都是新增的** —— 此前 bsp_caps.h
//    根本没有 IMU 这一行，五块板的能力表里也没有。tools/check_status_sync.py
//    的 CAP_IMPL 已同步加入 'BSP_HAS_IMU': 'bsp_imu_'，否则 R6 管不到它。
// v0.15.0 时验过的只有重力自洽（静止模长 1g），器件身份无判据。
// v0.16.0 手册入档后**身份也验了**：WHO_AM_I@0x00 = 0x05 与 Datasheet Table 23 一致。
// 本能力宏涉及的参数因此全为 [OK]，不构成 verified 的新缺口
// （但 IMU_INT(IO6) 仍是 [DOC] —— 驱动走轮询，那根脚不在本能力的必需集内）。
#define BSP_HAS_IMU             1
#define BSP_HAS_WIFI            1

// 重力小球判读工具（demo_gravity.cpp）：点屏幕生成小球，倾斜板子小球往低处滚。
// 运行时按 BOOT 键进出，默认不启动，**不参与自检，不影响 baseline 日志**。
//
// ⚠️ 刻意不叫 BSP_HAS_DEMO_GRAVITY。BSP_HAS_* 是能力宏，含义是「有此外设且
//    bsp_* 接口已实现」，要上 BOARD_MATRIX 的能力列、要被 check_status_sync.py
//    的 R6 管。这里没有新外设，只是一个判读工具的开关 —— 与 BSP_UI_REALTIME 同类。
//    把工具开关塞进能力命名空间，本表就会多出一列没有外设对应的 ✅。
#define BSP_DEMO_GRAVITY        1

// 阶段 2 判读台（bench.cpp）：把「必须靠人」的五项验证做成串口命令。
// 与 BSP_DEMO_GRAVITY 同类 —— **不是能力宏**，不上 BOARD_MATRIX，不被 R6 管。
// 这里没有新外设，只是一组判读工具的开关。
//
// ⚠️ **它现在挂在板级的 bsp_button_monitor() 里，而不是 main.cpp 的 loop()。**
//    正常位置应该是 main.cpp（和 BSP_DEMO_GRAVITY 一样），挪不过去的原因是
//    main.cpp 五块板共用，而 geek 板正在被并行调试，动共用文件会撞。
//    **这是临时安排，geek 那条线收工后应当挪回 main.cpp。**
//    副作用：重力小球开着时判读台收不到命令（那时 bsp_button_monitor() 不被调用）。
#define BSP_DEMO_BENCH          1

// 临时实机判读固件：跳过 14 项基线自检和重力小球，只保留阶段 2 菜单/串口命令。
// v0.22.0 交付前已关回 0；再开它必须只用于实机判读，不得拿来抓 baseline。
#define BSP_BENCH_ONLY          0

// 电池刷新行的屏幕行号 = 版本行(1) + 自检项(14) + 汇总行(1) = line 0..15 之后。
// v0.17.0 由 main.cpp 里写死的 14 挪到这里并改成 15：合并成 13 项后，
// 14 正好压在汇总行上，而汇总行是 EVALUATION.md B2/B3 的判读锚点。
// v0.19.0 加 ImuInt 项后 13→14 项，这个数随之 15→16。
// **改自检项数就要改这个数**，两者之间没有编译期检查 ——
// 漏改的表现是屏幕上汇总行被每 500ms 刷新一次的电池行盖掉，不会有编译错误。
#define BSP_UI_STATUS_LINE      16
