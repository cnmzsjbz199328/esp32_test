# BLE protocol v0.2 cross-board check — 2026-08-10

Four ECO nodes powered and advertising simultaneously, driven from the Windows
host over its own BLE radio. This is the first round with more than one node on
air at a time.

## Board identity

Serial banners were read before flashing to confirm which board sat on which
port.

| Board | Port | BLE address | Firmware |
|---|---|---|---|
| lcd_085 | COM7 | `10:51:DB:39:7F:61` | v0.11.0 built Aug 10 2026 |
| touch_lcd_154 | COM10 | `28:84:85:56:EC:39` | v0.22.0 built Aug 10 2026 |
| geek | COM11 | `8C:FD:49:93:77:F1` | v0.6.3 built Aug 10 2026 |
| epaper_154 | COM9 | `AC:27:6E:D1:E8:BD` | v0.7.10 built Aug 10 2026 |

The advertised suffix is the first three MAC bytes reversed, so
`10:51:DB:...` advertises as `ECO-lcd_085-DB5110`.

## Host regression

```powershell
py -3 tools/ble_protocol_regression.py --address <addr> --expect-type <board>
```

| Board | Result |
|---|---|
| lcd_085 | PASS |
| touch_lcd_154 | PASS |
| geek | PASS |
| epaper_154 | PASS |

The original diagnostic round negotiated MTU 387 because the protocol budget
was still 384 bytes. After the final v0.2 budget change, every board
negotiated MTU 259 and passed the full v0.2 suite again: `device_info`
identity and capabilities, `sys.ping`, `sys.info`, `state.get`, the `STATE`
notification with `rid=0`, and all seven error paths (unknown command,
unsupported version, zero request ID, missing operation, invalid JSON,
oversized message).

Final host-side stored `sys.info` sizes:

| Board | Stored response |
|---|---|
| lcd_085 | 237 |
| touch_lcd_154 | 247 |
| epaper_154 | 238 |
| geek | 177 |

The runner reads the response characteristic after `sys.info` and fails when
that stored value exceeds `MAX_MESSAGE_BYTES`, so this is the enforced budget,
not a visual inspection.

## Capability and state coverage

The state snapshot tracks the declared capabilities rather than a fixed shape:

- `geek` declares only `display` and `wifi`, and its state body carries
  `uptime_ms` alone.
- The other three declare `battery`, and their state bodies add `mv`, `level`
  and `charging`.

`epaper_154` reported `mv` near 2000 while running on battery. Battery
calibration is deliberately out of scope, so this number is not a pass
criterion.

## Nodes were advertising anonymously

With four nodes on air, `--name` could not tell them apart: every scanner saw
the ECO service but no local name, so the runner's "expected exactly one
target" check failed and selection had to fall back to `--address`.

This was first read as a Windows limitation. It was not. The nodes never put
their name on air. `enableScanResponse(true)` was set but no scan response data
was ever supplied, and the name does not fit in the advertisement itself: the
128-bit service UUID takes 16 of its 31 bytes. The Cardputer's own NimBLE
active scan confirmed it independently — `haveName()` was false for all four.

`ecp_ble_begin` now builds a `NimBLEAdvertisementData` carrying the local name
and sets it as the scan response. Verified by flashing geek alone and
re-scanning: geek reported `ECO-geek-49FD8C` while the three unpatched boards
were still anonymous. After flashing all four, every board reports its name,
including the longest one (`ECO-touch_lcd_154-858428`, 24 characters), and
`--name ECO-geek` selects uniquely with four nodes on air.

The full regression was re-run on all four boards by name after the change:
all PASS.

## Identity assertion

Selecting by address gives no evidence that the intended board answered.
`--expect-type` asserts `device_info.type` after connecting. Negative-tested by
pointing lcd_085's address at `--expect-type geek`, which fails with
`expected board type geek, connected to lcd_085`.

## Per-board confirmation through the Cardputer

All four boards were opened from the console and driven through `sys.ping`,
`sys.info` and `state.get`. Capability-dependent behaviour matched the
declarations:

| Board | Capabilities seen | `state.get` body |
|---|---|---|
| geek | `display,wifi` | `uptime_ms` only |
| lcd_085 | includes `led.rgb` | `uptime_ms` + battery |
| touch_lcd_154 | includes `touch`, `imu` | `uptime_ms` + battery |
| epaper_154 | includes `touch` | `uptime_ms` + battery |

`sys.ping` and `state.get` succeeded on all four. Backing out with `` ` ``
logged `reason=534` (0x16, connection terminated by local host) and returned to
the scan page.

After the 256-byte budget and identity shrink, the Cardputer was reflashed and
used as a NimBLE central again. All four boards were opened manually and
`sys.info` was requested from the device page. The log contains no
`undecodable`, `reread`, or timeout entries.

| Board | `device_info` read | `sys.info` notify |
|---|---|---|
| touch_lcd_154 | 200 | 245 |
| epaper_154 | 191 | 236 |
| lcd_085 | 190 | 235 |
| geek | 130 | 175 |

Full trace: `baseline/cardputer_center_manual_20260810.log`.

## NimBLE-Arduino 2.3.6 corrupts any GATT value over ~275 bytes

This is the root cause of the `sys.info` failures on the Cardputer, and it is a
library bug, not a protocol or MTU problem. The link negotiated MTU 387 and the
payload was 293 bytes, well inside the 384-byte notification limit.

Both central-side receive paths take the length from the whole mbuf chain but
copy from the first mbuf only:

`NimBLERemoteValueAttribute.cpp` (reads):

```cpp
uint16_t data_len = OS_MBUF_PKTLEN(attr->om);   // total length of the chain
valBuf->append(attr->om->om_data, data_len);    // start of the first mbuf
```

`NimBLEClient.cpp` (notifications) does the same with
`event->notify_rx.om`. Once a value spans more than one mbuf, the copy runs off
the end of the first buffer and drags in whatever follows it in memory. The
correct call is `os_mbuf_copydata`.

The evidence is unambiguous once the payload is dumped as hex instead of as a
string:

```
reread size=293 strlen=279
tail: 62 61 74 74 65 72 8C 5B CF 3F 00 00 00 00 ...
       b  a  t  t  e  r  |--0x3FCF5B8C--|
```

`0x3FCF5B8C` and `0x3FC9E2E0` are ESP32-S3 internal SRAM addresses: the tail is
pointers and zeroes from adjacent heap. Valid data ends at **275 bytes**, the
capacity of the first mbuf, while the reported length stays 293.

Reading the payload as text hid this twice. As a C string it stopped at the
first NUL and ArduinoJson reported `IncompleteInput`, which reads like
truncation; constructed with an explicit length it reported `InvalidInput`.
Neither error names the real problem. Only the hex dump did.

The Windows host is unaffected, since it does not use this library. That is why
three rounds of host regression, and `geek` on the Cardputer, all passed: every
payload involved was under 275 bytes.

### Resolution

The protocol adopted a 256-byte response budget and dropped the derived `name`
field from the identity shape. That alone was not enough: `touch_lcd_154` came
out at 261 bytes, five over, confirmed on hardware by the node's own warning
with `MAX_MESSAGE_BYTES` set to 256 and MTU therefore 259:

```
[ecp] WARNING notify payload 261 B over limit 256 (mtu 259); listeners see it truncated
[ecp] response rid=102 code=OK len=261
```

`firmware` carried the same kind of redundancy as `name`: its banner form leads
with the board id, which `type` supplies in the same object. Dropping the
prefix in the GATT identity only — the boot banner is unchanged — brought every
board inside the budget:

| Board | before | after |
|---|---|---|
| touch_lcd_154 | 261 | 247 |
| epaper_154 | 252 | 238 |
| lcd_085 | 245 | 237 |
| geek | 182 | 177 |

All four boards pass the v0.2 regression against the new wire format. The
runner now reads the response characteristic after `sys.info` and fails if the
stored value exceeds the budget, so the limit cannot quietly drift again as
capability lists grow.

### Consequences

Response size is now a hard protocol constraint, not a preference. During the
diagnostic round, the payloads were inside the then-current 384-byte protocol
budget but still crossed the NimBLE central's mbuf-chain corruption point:

| Limit | Bytes | Set by |
|---|---|---|
| `MAX_MESSAGE_BYTES` | 384 | protocol before the final budget change |
| Notification payload | MTU − 3 = 384 | ATT, this link |
| **Usable value, NimBLE central** | **~275** | library bug |

Original failing payloads before the identity shrink:

| Payload | Bytes |
|---|---|
| `sys.info` touch_lcd_154 | 293 — over |
| `sys.info` epaper_154 | 278 — over |
| `sys.info` lcd_085 | 271 — just under |
| `sys.info` geek | 205 |
| `device_info` read, worst board | 248 |

After the final 256-byte budget, derived `name` removal, and version-only
`firmware` field, the active payloads are:

| Payload | Bytes |
|---|---|
| `sys.info` touch_lcd_154 | 247 |
| `sys.info` epaper_154 | 238 |
| `sys.info` lcd_085 | 237 |
| `sys.info` geek | 177 |
| `device_info` read, worst board | 200 |

`touch_lcd_154` is still the tightest case, with only 9 bytes left under the
budget. New capability strings must therefore be treated as protocol-size
changes, not harmless metadata.

The read-back fallback in the console does not help here: the read path carries
the same bug. It stays in place because it is correct for the ATT notification
limit, which is a real and separate constraint, demonstrated below.

## `sys.info` arrives truncated over notifications

`sys.info` failed to decode on every board except `geek`. The log separates
cause from symptom: the GATT **read** of the info characteristic on connect
returned the full document every time, including the longest one, while the
same content delivered as a **notification** was cut off mid-string.

A notification is capped at `ATT_MTU - 3` and cannot be continued the way a
read can. The Windows host negotiates MTU 387 and receives everything whole,
which is why three rounds of host regression never saw this. `geek` escapes
because its two-capability response is around 200 bytes.

Measured truncation lengths from the console log clustered near 277 bytes,
against full responses of roughly 300. The exact MTU for this link is still
unmeasured; the console now prints it on connect.

Two changes:

- The console retries an undecodable notification with a GATT read of the
  response characteristic. Nodes set the value before notifying, so the whole
  payload is still there, and reads continue across MTU boundaries.
- Nodes now log a warning when a payload exceeds the connected peer's
  notification limit, instead of truncating in silence.

The constraint is documented in `docs/BLE_PROTOCOL_V0_2.md`.

## Controller

The Cardputer previously connected to the first ECO node its scan saw, with no
way to pick a target, which makes per-board verification a coin toss once more
than one node is powered. It now runs a two-page console: a scan list with a
cursor, and a device page showing type, id, capabilities and live state with
keys for `sys.ping`, `sys.info` and `state.get`. Its scan log shows all four
boards resolved by type.

Three console defects were found and fixed while using it:

- The scan used NimBLE's default duplicate filter, so a node was reported once
  and never again: RSSI froze at the first sighting and a node that rebooted
  mid-session never reappeared. A nine-minute recording with four nodes powered
  contained no ECO advertisements at all.
- Repainting the whole screen on every refresh flickered. Rendering is now
  diffed per text row against what is already on the panel, so a state update
  every five seconds repaints one 8-pixel band.
- `connect_selected` set a "connecting" status and then blocked for a second or
  two before anything was drawn, so the message never appeared and the console
  looked frozen. Connecting now paints the device page first and fills the
  fields in as they arrive.

Holding the other nodes in reset over USB was tried first and does not work:
resetting an ESP32-S3 also resets its USB-Serial-JTAG peripheral, the device
re-enumerates, and the asserted RTS line is lost. Device selection has to live
in the controller.
