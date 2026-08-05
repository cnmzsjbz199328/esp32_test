# 新板级（Board）接入指南

1. 在 `boards/` 下创建新板级目录。
2. 建立 `bsp_caps.h`、`bsp_pins.h`（全 `[DOC]` 标记）、`board.cpp`、`docs/SOURCES.md` 及 `docs/hardware_config.md`。
3. 在 `platformio.ini` 中新增对应 `[env:<board_id>]` 配置。
4. 确保 `python tools/check_layering.py` 与 `python tools/check_status_sync.py` 门禁无误通过。
