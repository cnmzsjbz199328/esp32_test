# Cardputer-Adv ↔ lcd_085 BLE 互操作记录

| 项目 | 结果 |
|---|---|
| 日期 | 2026-08-09 |
| 控制端 | Cardputer-Adv，COM8，MAC `28:84:85:76:97:F0` |
| 节点 | Waveshare ESP32-S3-LCD-0.85，COM7，MAC `10:51:DB:39:7F:60` |
| 节点自检 | `11 PASS / 0 WARN / 0 FAIL` |
| 发现 | PASS：Cardputer 过滤并发现 Service UUID `7e0d0001-7b83-4b74-9d5c-6b5851120001` |
| 连接 | PASS：GATT 连接成功，协商 MTU 255 |
| 身份读取 | PASS：读取 226 B `device_info`；`type=lcd_085`、`id=s3-DB5110` |
| 命令编码缺陷 | 首轮发现：Cardputer 的 C 字符串写入缺少长度，节点正确返回 `BAD_REQUEST / invalid json` |
| 修复 | 使用显式 `std::string` 写入 JSON；Cardputer 重建并重刷成功 |
| `sys.ping` | PASS：修复后由操作者在 Cardputer 屏幕确认预期 `pong` 结果；串口监听窗口未覆盖该次人工按键，因此此项为人工可见证据 |

## 保留的原始证据

- Cardputer 原厂 Flash 备份与恢复说明：[CARDPUTER_ADV_FACTORY_BACKUP_20260809.md](CARDPUTER_ADV_FACTORY_BACKUP_20260809.md)
- 原厂备份读取日志：`baseline/cardputer_adv_factory_backup_20260809.log`
- 当前协议：[`docs/BLE_PROTOCOL_V0_1.md`](../docs/BLE_PROTOCOL_V0_1.md)

## 结论

v0.1 的最小闭环已完成：发现生态节点、建立连接、识别节点类型与能力、发送基础命令并得到可见响应。后续接入新板时，应复用同一 Service UUID、GATT 表和消息 envelope，并为每块板新增同样的实机记录。
