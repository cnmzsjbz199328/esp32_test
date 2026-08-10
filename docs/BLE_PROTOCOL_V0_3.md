# Personal Device Ecosystem BLE Protocol v0.3

Status: implemented. `ui.message`, `display.clear`, and `led.set` have
four-board BLE regression evidence (cardputer, epaper_154, geek, lcd_085).
`device.reboot` and `input.key` are deferred; see the v0.3+ backlog section.

## Scope

v0.2 is read-only: a central discovers a node, learns what it is, and watches
its state. v0.3 adds the first commands that *change* something on the node.

The v0.2 discovery, request/response envelope, request IDs, state channel, and
disconnect behaviour carry over unchanged. The response size budget stays at 256
bytes.

## Principle: commands express intent, not input

Every v0.3 command says *what should happen*, never *which button was pressed*.
A node must not need to know whether the operator used a Cardputer keyboard, a
phone app, or a test script.

This matters because the controller has its own local UI. Controller-local
actions (cursor movement, page navigation) are controller state and never leave
the controller. Only the operator's intent crosses the radio.

The one deliberate exception is `input.key` (deferred, see backlog). It is
exceptional on purpose: it is capability-gated and carries semantic keys, not
scancodes.

## Capability gating

Each command names the capability a node must declare in `sys.info` for the
command to be valid on that node. A node that does not declare the capability
rejects the command with `UNSUPPORTED`.

The shared protocol header (`ecosystem_protocol.h`) carries the full v0.3
operation list as compile-time constants, so every node can answer `UNSUPPORTED`
without parsing the op string. The cost is a small static table on each node and
one response code distinct from `UNKNOWN_COMMAND`.

## Error code priority

When a command fails, validation runs in this fixed order:

1. **Envelope validation** — `v`, `rid`, `op` present and well-formed.
   Failure: `BAD_REQUEST`.
2. **Parameter validation** — required fields present, types and ranges correct.
   Failure: `BAD_REQUEST`.
3. **Capability check** — the node declares the required capability.
   Failure: `UNSUPPORTED`.

Parameter validation comes before the capability check. A request with a
malformed `r` field returns `BAD_REQUEST` even on a board that does not declare
`led.rgb`. This order is the implementation's actual behaviour and must be
preserved in any re-implementation.

## Commands

| Operation | Capability | Parameters | Effect |
|---|---|---|---|
| `ui.message` | `display` | top-level `"message":"..."` | Show a short message on the node's screen |
| `display.clear` | `display` | none | Clear whatever `ui.message` put there |
| `led.set` | `led.rgb` | top-level `"r":0,"g":0,"b":0` | Set the RGB LED colour |

### `ui.message`

`message` is required. There is no timeout field in v0.3; the message stays
until `display.clear` or the next `ui.message`.

`message` is capped at 96 bytes. A longer value is `BAD_REQUEST` rather than
silently truncated. The 96-byte cap, combined with the JSON envelope, keeps the
response inside the 256-byte application budget.

**Epaper behaviour**: a node with a slow panel (epaper_154) answers `OK` before
the physical panel refresh completes. The caller receives `OK`, the panel
finishes refreshing asynchronously, and no busy status is reported. This is the
implemented behaviour and the documented contract. A caller must not assume the
display has updated when the response arrives; it must allow a panel-dependent
settle time if visual confirmation matters.

### `display.clear`

Clears the display state set by `ui.message`. No parameters. `OK` on a board
that declares `display`; `UNSUPPORTED` on all others.

### `led.set`

`r`, `g`, `b` are 0–255 and all required. Out-of-range is `BAD_REQUEST`.
Of the four boards in the initial regression, only `lcd_085` declares `led.rgb`.
This makes `led.set` the canonical test of capability gating: the same command
must succeed on `lcd_085` and return `UNSUPPORTED` on the other three.

## New capability constants (v0.3)

| Name | Meaning |
|---|---|
| `input.remote` | Node accepts `input.key` events from a controller (deferred) |

## Response size budget

Inherited from v0.2: 256 bytes (`MAX_MESSAGE_BYTES`). Any v0.3 command whose
response can grow with board configuration must be designed against this budget
from the start.

The mbuf defect in NimBLE-Arduino 2.3.6 (`NIMBLE_ARDUINO_MBUF_CHAIN_ISSUE_DRAFT.md`)
sets a practical ceiling below 256 bytes on un-patched centrals. The 256-byte
budget keeps every response safe regardless of whether the central has the fix.

## Acceptance criteria (met)

- All node builds compile with the shared operation and capability constants.
- `led.set` succeeds on `lcd_085` and returns `UNSUPPORTED` on `epaper_154`,
  `touch_lcd_154`, and `geek`.
- `ui.message` renders on all four boards; epaper answers `OK` before the panel
  finishes refreshing.
- The regression runner covers each command's success path and its
  argument-validation failures.
- The Cardputer console shows only the commands the connected node's capabilities
  allow.

## v0.3+ backlog

These items were scoped for v0.3 but deferred. They do not affect the v0.3 wire
format.

### `device.reboot`

Capability: none (any node). Parameter: top-level `"confirm": true`; anything
else is `BAD_REQUEST`. The node answers `OK` *before* calling `esp_restart()`;
the central must handle the disconnect that follows. Implementation note: the
notify path must flush before the reset — queued writes are not guaranteed to
transmit if the stack is torn down immediately.

Deferred because: once this command lands, an unauthenticated BLE write can
restart any node. v0.4 pairing and write authorisation should land first, or at
minimum be scheduled immediately after.

### `input.key`

Capability: `input.remote`. Parameter: `"key"` is one of `up`, `down`, `left`,
`right`, `enter`, `back`, `char`. When `key` is `char`, a `char` member carries
a single character. Scancodes and modifier bitmaps stay on the controller.

Deferred because: to verify `input.key` the node needs navigable UI (cursor,
pages). `geek` currently declares only `display, wifi` — nothing on the node
side can be driven by key events until a UI layer exists. This is application
work, not protocol work, and should not block v0.3 definition.
