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

使用 UTF-8 JSON，单条应用消息不超过 384 B。节点和 Cardputer 会请求 ATT MTU 387（384 B payload 加 3 B ATT 开销）；需要完整 Notify 响应的 Client 也必须协商到该值。请求必须包含版本 `v:1`、非零请求 ID `rid` 和命令 `op`；未知字段忽略，未知命令返回 `UNKNOWN_COMMAND`。

```json
{"v":1,"rid":1,"op":"sys.ping"}
```

```json
{"v":1,"rid":1,"ok":true,"code":"OK","body":{"message":"pong"}}
```

一期只有 `sys.ping`（回 `pong`）和 `sys.info`（在 `body` 返回 device-info 对象）。`device_info` 必含 `v`、`id`、`type`、`name`、`firmware`、`capabilities`。Client 在 3 秒内未收到同一 `rid` 的回包即判定超时，且不自动重试；收到意外 `rid` 的 Notify 必须忽略。Cardputer 在连接断开后回到扫描状态，等待操作员再次选择连接。

## 验收

本地：Cardputer 客户端及至少一个节点环境均可编译，UUID 和命令常量只定义在 `lib/ecosystem_protocol/`。

实机：Cardputer 扫描节点，按 G0 连接并读取 `device_info`，再发送 `sys.ping`；屏幕和串口均看到同一 `rid` 的 `pong` Notify。

### 可重复回归

在 Windows 主机上安装一次依赖并保持**仅一块**目标节点在附近广播：

```powershell
py -3 -m pip install -r tools/requirements-ble.txt
py -3 tools/ble_protocol_regression.py --name ECO-lcd_085
```

脚本通过 Service UUID 发现和连接节点，读取并校验 `device_info`，然后校验 `sys.ping`、`sys.info`、未知命令、版本不匹配、零 `rid`、缺少 `op`、非法 JSON 与超过 384 B 的消息。Windows 可能不回传 GAP 本地名称；在只有一个节点广播时，脚本会安全地按 Service UUID 选择它，并在连接后校验 `device_info`。有多个节点时，改用 `--address <BLE-address>`。每块新接入板至少运行一次，并将完整输出归档到 `baseline/`。
