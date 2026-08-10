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
