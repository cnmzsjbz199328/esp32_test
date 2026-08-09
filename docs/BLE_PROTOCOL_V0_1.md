# 个人设备生态 BLE 协议 v0.1

> 状态：本地构建验证中。此版本只定义发现、连接、身份识别和两条无副作用命令；不包含状态同步、配置写入、重启或 OTA。

## 角色与范围

- 所有 ESP32 节点是 GATT Server；Cardputer-Adv 是一期唯一的交互式 GATT Client/Central。
- 一个节点一期只接受一个交互式控制端。多控制端仲裁与 AMOLED 状态订阅延后。
- BLE 是控制平面；连续音频、固件传输和大数据不在本协议中。

## 发现与 GATT

节点广播 Service UUID `7e0d0001-7b83-4b74-9d5c-6b5851120001`。Client 只显示含该 UUID 的设备。广播名 `ECO-<board_id>-<mac_suffix>` 仅供人读；稳定身份以连接后 `id` 字段为准。

| 特征 | UUID 后缀 | 属性 | 用途 |
|---|---:|---|---|
| `device_info` | `0002` | Read | 身份、固件和能力 |
| `command` | `0003` | Write with response | 写入 JSON 命令 |
| `response` | `0004` | Read + Notify | 命令回包 |

所有特征 UUID 共用后缀 `7b83-4b74-9d5c-6b5851120001`。

## 消息与命令

使用 UTF-8 JSON，单条应用消息不超过 384 B；GATT 可按协商 MTU 分段传输特征值。请求必须包含版本 `v:1`、非零请求 ID `rid` 和命令 `op`；未知字段忽略，未知命令返回 `UNKNOWN_COMMAND`。

```json
{"v":1,"rid":1,"op":"sys.ping"}
```

```json
{"v":1,"rid":1,"ok":true,"code":"OK","body":{"message":"pong"}}
```

一期只有 `sys.ping`（回 `pong`）和 `sys.info`（在 `body` 返回 device-info 对象）。`device_info` 必含 `v`、`id`、`type`、`name`、`firmware`、`capabilities`。Client 在 3 秒内未收到同一 `rid` 的回包即判定超时，且不自动重试。

## 验收

本地：Cardputer 客户端及至少一个节点环境均可编译，UUID 和命令常量只定义在 `lib/ecosystem_protocol/`。

实机：Cardputer 扫描节点，按 G0 连接并读取 `device_info`，再发送 `sys.ping`；屏幕和串口均看到同一 `rid` 的 `pong` Notify。
