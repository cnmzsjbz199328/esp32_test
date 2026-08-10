# BLE Protocol v0.3 Regression - 2026-08-10

Host: Windows / Python bleak runner  
Firmware build date reported by nodes: Aug 10 2026  
Runner: `tools/ble_protocol_regression.py`

## Ports and BLE identities

| Board | USB port | BLE address | Advertised name |
|---|---:|---|---|
| `lcd_085` | COM7 | `10:51:DB:39:7F:61` | `ECO-lcd_085-DB5110` |
| `touch_lcd_154` | COM10 | `28:84:85:56:EC:39` | `ECO-touch_lcd_154-858428` |
| `geek` | COM11 | `8C:FD:49:93:77:F1` | `ECO-geek-49FD8C` |
| `epaper_154` | COM9 | `AC:27:6E:D1:E8:BD` | `ECO-epaper_154-6E27AC` |
| Cardputer controller | COM8 | n/a | flashed `cardputer` env |

## Commands covered

- `sys.ping`, `sys.info`, `state.get`
- `ui.message`
- `display.clear`
- `led.set`
- unknown command -> `UNKNOWN_COMMAND`
- unsupported version / zero rid / missing op / invalid JSON / oversized write -> `BAD_REQUEST`
- every stored response stayed within the 256-byte budget

## Results

| Board | Result | Notes |
|---|---|---|
| `lcd_085` | PASS | `led.set` returned `OK`; manual LED probe set RGB to `32,0,48` |
| `touch_lcd_154` | PASS | `led.set` returned `UNSUPPORTED`; invalid RGB returned `BAD_REQUEST` |
| `geek` | PASS | `led.set` returned `UNSUPPORTED`; display commands returned `OK` |
| `epaper_154` | PASS | display commands returned `OK`; response was not blocked past the runner timeout |

## Manual visible probe

After the scripted regressions, the host sent:

- `ui.message` with `message:"V0.3 OK <board>"` to all four nodes.
- `led.set` with `r:32,g:0,b:48` to `lcd_085`.

All five manual writes returned `OK`. Visual confirmation is by operator
observation at the bench.

## Implementation notes found during test

- Nested `body` parameters were removed from the MVP wire shape after hardware
  test showed fragile parameter access on-node.
- `ui.message` now uses top-level `message`; `led.set` uses top-level `r/g/b`.
- ArduinoJson string defaulting must use `| ""` for command parameters; `|
  nullptr` caused present string fields to be treated as missing.
