# Personal Device Ecosystem BLE Protocol v0.3 (draft)

Status: draft implemented for the MVP command set. `ui.message`,
`display.clear`, and `led.set` have four-board BLE regression evidence.
`device.reboot` and `input.key` remain future v0.3 candidates.

## Scope

v0.2 is read-only: a central can discover a node, learn what it is, and watch
its state. v0.3 adds the first commands that *change* something on the node.

The v0.2 discovery, request/response envelope, request IDs, state channel, and
disconnect behaviour stay as-is. Its response budget is tightened to 256 bytes,
the redundant derived `name` field is removed from the identity shape, and
`firmware` carries only the version suffix because `type` already carries the
board id.

## Principle: commands express intent, not input

Every v0.3 command says *what should happen*, never *which button was pressed*.
A node must not need to know whether the operator used a Cardputer keyboard, a
phone app, or a test script.

This matters because the controller has its own local UI. Cardputer keys that
move a cursor or open a device page are controller state and never leave the
controller. Only the operator's intent crosses the radio.

The one deliberate exception is `input.key`, below, and it is exceptional on
purpose: it is capability-gated, and it carries semantic keys, not scancodes.

## Capability gating

Each command below names the capability a node must declare in `sys.info` for
the command to exist on that node.

A node that does not declare the capability rejects the command. Two options,
pick one before implementing:

- **Registry-only (cheapest).** Nodes register handlers only for what they can
  do, and anything else falls through to the existing `UNKNOWN_COMMAND`. No new
  code, no new error code, and the error path is already covered by the
  regression suite. The client cannot tell a typo from an unsupported board.
- **Explicit `UNSUPPORTED`.** The shared header carries the full v0.3 operation
  list, so a node can tell "this op exists in the protocol but not on me" from
  "no such op". Costs a static table on every node and one new response code.

Decision: `UNSUPPORTED`. A controller building a menu wants to grey out
what a board cannot do and to distinguish that from a version mismatch, and the
static table is a handful of bytes.

## Commands

| Operation | Capability | Parameters | Effect |
|---|---|---|---|
| `ui.message` | `display` | top-level `"message":"..."` | Show a short message on the node's screen |
| `display.clear` | `display` | none | Clear whatever `ui.message` put there |
| `led.set` | `led.rgb` | top-level `"r":0,"g":0,"b":0` | Set the RGB LED colour |
| `device.reboot` | none | top-level `"confirm":true` | Restart the node; debug aid; not in the MVP |
| `input.key` | `input.remote` | top-level `"key":"up"` | Deliver one semantic key event; not in the MVP |

### `ui.message`

`message` is required. In the MVP there is no timeout field; the message stays
until `display.clear` or the next `ui.message`. A node with a slow panel
(epaper) must answer `OK` before the physical panel refresh finishes.

`message` is capped so the whole request fits `MAX_MESSAGE_BYTES` (256). The
implemented cap is 96 bytes, leaving room for the envelope; longer text is
`BAD_REQUEST` rather than silently truncated.

### `led.set`

`r`, `g`, `b` are 0-255 and all required. Out-of-range is `BAD_REQUEST`.
Of the boards tested so far only `lcd_085` declares `led.rgb`, which makes this
the natural first test of capability gating: the same command must succeed on
lcd_085 and be rejected by the other three.

### `device.reboot`

`confirm` must be literally `true`; anything else is `BAD_REQUEST`. The node
answers `OK` *before* rebooting, otherwise the central sees a timeout on a
command that worked. The central should expect the disconnect that follows.

### `input.key`

For nodes with no input hardware of their own. `geek` declares only
`display,wifi` — no touch, no keys — so today nothing can drive it except a
reflash.

`key` is one of `up`, `down`, `left`, `right`, `enter`, `back`, `space`,
`char`, `backspace`. When `key` is `char`, a `char` member carries a single
character. Scancodes, row and column indices, and modifier bitmaps stay on
the controller.

`input.key` is the primary path for the Cardputer keyboard: per the Remote
Controller Boundary Constitution in `AGENTS.md`, the controller forwards keys
and never owns board business state. A board that accepts text input (e.g.
`amoled_206`'s WifiModal/NoteApp) must interpret `char`/`backspace` locally
against its own focused field — it must not depend on the controller sending
a fully-formed string. `input.text` (see `docs/BLE_INPUT_AND_UI_ROADMAP.md`)
exists as a management/automation shortcut for callers that already have a
whole string (a phone app paste, a test script) and is not the default
Cardputer typing path.

A node opts in by declaring the new `input.remote` capability. Boards that have
their own touch or buttons are not required to declare it.

## New capability

| Name | Meaning |
|---|---|
| `input.remote` | Node accepts `input.key` events from a controller |

## Response size budget

A NimBLE central cannot receive a GATT value larger than roughly 275 bytes
without corruption, because NimBLE-Arduino 2.3.6 copies from the first mbuf
using the whole chain's length. Details and evidence are in
`baseline/BLE_PROTOCOL_V0_2_CROSSCHECK_20260810.md`. Both notifications and
reads are affected, so there is no client-side workaround.

That makes a response size budget part of the protocol rather than a style
preference. The oversized `sys.info` variants are brought under it by removing
the derived `name` field from the identity shape and by dropping the board-id
prefix from `firmware`.

Decision: **Both**. The protocol declares a 256-byte application-response
budget now, and the Cardputer will pin a patched NimBLE-Arduino dependency with
`os_mbuf_copydata` in both central receive paths once the fork is published.
The budget remains necessary after that fix because ATT notifications still
obey `MTU - 3`, and a central may negotiate a smaller MTU. The fork is a
separately maintained dependency and must not be replaced by an unreviewed
local patch or an unpinned moving branch.

Options considered:

- **Budget the payload.** Declare a hard cap (256 bytes is a clean number with
  margin) and keep every response inside it. `sys.info` needs to shrink:
  dropping `name` from the identity shape and the board-id prefix from
  `firmware` loses nothing, since both values are already present as `type` and
  `id`.
  This changes the v0.2 wire format and the regression's `device_info`
  assertions.
- **Carry a patched library.** Pin NimBLE-Arduino as a git dependency with
  `os_mbuf_copydata` in both paths. Fixes the cause and lifts the ceiling to
  the ATT limit, at the cost of owning a fork.
- **Both.** Patch so the ceiling is real, and still budget responses, because
  the ATT notification limit of MTU − 3 exists regardless and a central may
  negotiate a smaller MTU than 387.

The NimBLE defect should be reported upstream with the mbuf-chain reproduction
and the two affected source locations. Until a reviewed fork is available, the
256-byte budget is the active compatibility rule.

Any v0.3 command whose response can grow with board configuration — anything
echoing a capability list, a device list, or caller-supplied text — has to be
designed against this budget from the start. `ui.message` is the obvious one:
its 96-byte text cap plus the envelope must stay inside whatever is agreed.

## Open questions

- Should `ui.message` be allowed to fail with a "busy" code on a board that is
  mid-refresh, or always queue? Queueing is simpler for the client; a code is
  more honest about epaper.
- `device.reboot` is unauthenticated in this draft. Everything here is, which
  is fine while the protocol is read-mostly on a private desk, and stops being
  fine once commands can change device behaviour. Pairing and write
  authorisation are the natural v0.4 topic and should land before this protocol
  meets anything but our own boards.

## Acceptance criteria

- All node builds compile with the shared operation and capability constants.
- `led.set` succeeds on lcd_085 and is rejected on epaper_154, touch_lcd_154
  and geek with the agreed code.
- `ui.message` renders on all four boards; epaper is allowed to be slow but not
  to delay its response.
- The regression runner covers each new command's success path and its
  argument-validation failures.
- The Cardputer console offers only the commands the connected node's
  capabilities allow.
