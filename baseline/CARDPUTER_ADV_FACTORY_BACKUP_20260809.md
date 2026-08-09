# Cardputer-Adv 原厂 Flash 备份

| 项目 | 值 |
|---|---|
| 日期 | 2026-08-09 |
| 设备 | M5Stack Cardputer-Adv，ESP32-S3FN8，8 MB Flash |
| USB 身份 | COM8 / MAC `28:84:85:76:97:F0` |
| 原件 | `backup_cardputer_adv_factory_20260809.bin`（不入库） |
| 长度 | 8,388,608 B (`0x800000`) |
| SHA-256 | `b6ee22c4c2e3866ee0072e98ca5adefba2d7f06aeb039e28ffc9f19caad8e4d7` |
| 读取证据 | `baseline/cardputer_adv_factory_backup_20260809.log` |

该备份在任何 Cardputer 固件写入之前完成。恢复时先确认设备仍为 COM8、先核对 SHA-256，再执行：

```powershell
$tool = 'C:\Users\tj169\.platformio\packages\tool-esptoolpy\esptool.py'
python $tool --chip esp32s3 --port COM8 --baud 921600 write_flash 0x0 backup_cardputer_adv_factory_20260809.bin
```

恢复命令会覆盖 Cardputer 的整个 8 MB Flash；仅在明确需要恢复原厂状态时使用。
