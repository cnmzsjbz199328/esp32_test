# Personal Device Ecosystem BLE Protocol v0.2

Status: implementation in progress.

## Scope

v0.2 keeps the v0.1 discovery, identity, request/response, request ID, and
disconnect behavior. It adds a canonical capability vocabulary, a command
registry, `state.get`, and a state notification characteristic.

## GATT additions

The state characteristic uses UUID suffix `0005` and has `Read | Notify`
properties. Its value is a UTF-8 JSON state object. The existing response
characteristic remains the command response channel.

## Commands

| Operation | Meaning |
|---|---|
| `sys.ping` | Return `body.message = "pong"` |
| `sys.info` | Return the device identity and canonical capabilities |
| `state.get` | Return the current state snapshot |

## Response size budget

`MAX_MESSAGE_BYTES` is 256 bytes. The identity fields are limited to `id`,
`type`, `firmware`, and `capabilities`; the advertised `name` is derived from
`type` and `id` and is not repeated in the GATT identity value or `sys.info`.
This leaves margin below the smallest central receive budget observed with
NimBLE-Arduino 2.3.6 while the central-side mbuf copy fix is carried
separately.

`firmware` carries the version only. The banner form leads with the board id,
which `type` already provides in the same object, and repeating it costs 14
bytes on the longest board name — enough on its own to put `touch_lcd_154`
over the budget. The boot banner keeps its own format; only the GATT identity
drops the prefix.

Measured against the budget, worst case per board:

| Board | `sys.info` response |
|---|---|
| touch_lcd_154 | 247 |
| epaper_154 | 238 |
| lcd_085 | 237 |
| geek | 177 |

The regression reads the response characteristic after `sys.info` and fails if
the stored value exceeds the budget, so this stays enforced rather than
aspirational. It reads rather than trusting the notification, because a
notification is capped at `MTU - 3` and would hide an oversized payload by
truncating it.

## Message size and the notification limit

`MAX_MESSAGE_BYTES` (256) bounds an application message. It is not what a
single notification can carry.

A notification is capped at `ATT_MTU - 3` for the link and, unlike a GATT read,
cannot be continued: a longer payload is cut off on the air and neither end
raises an error. The limit therefore depends on the negotiated MTU, and a
central is free to negotiate less than a node offers.

Nodes request `MAX_MESSAGE_BYTES + 3`, so a link that agrees to it carries any
budget-conforming response in a single notification with nothing to spare. That
equality is deliberate: it makes the budget the single number to reason about,
and any response that violates the budget is also the one that gets truncated,
which the node reports rather than hiding.

Nodes set the characteristic value before notifying, so the complete payload
stays readable:

- A client that only listens to notifications must treat an undecodable
  payload as "possibly truncated", not as a protocol error.
- Reading the response characteristic returns the whole value, because reads
  continue across MTU boundaries.

Nodes log a warning when a payload exceeds the connected peer's notification
limit. A response that cannot be delivered in one notification is a design
smell: prefer keeping responses small enough for a conservative MTU over
relying on the read fallback.

## State shape

The first state snapshot is intentionally small and board-independent:

```json
{"uptime_ms":12345,"battery":{"mv":4100,"level":92,"charging":false}}
```

The `battery` member is omitted when the board has no battery capability.
Nodes notify the current snapshot periodically while a central is connected.
Clients must ignore unknown state members for forward compatibility.

## Acceptance criteria

- All node builds compile with the shared UUIDs and capability constants.
- `state.get` returns a response with the matching `rid` and `body` state.
- A subscribed client receives state notifications without issuing a command.
- Cardputer displays a received state notification and continues its v0.1
  response timeout and disconnect recovery behavior.
