# NimBLE-Arduino issue draft: central GATT read copies full mbuf-chain length from first mbuf pointer

## Title

Central GATT read corrupts values that span multiple `os_mbuf` buffers

## Environment

- NimBLE-Arduino: 2.3.6
- Platform: ESP32-S3, Arduino framework through PlatformIO
- Role affected: central/client
- Payload type: GATT characteristic read and notification

Note: in local 2.3.6 sources, both read and notification paths have this
pattern. In upstream `master` checked on 2026-08-10, notification handling
appears to have been changed to walk the mbuf chain before invoking the
callback, but the read path still appears to use the problematic pattern below.

## Summary

The central-side read path computes the payload length from the whole mbuf
chain with `OS_MBUF_PKTLEN(...)`, but copies data starting at only the first
mbuf's `om_data`. When the received value spans more than one mbuf, the code
reads past the end of the first buffer and includes adjacent memory in the
application payload.

Observed result: JSON values around 293 bytes are delivered with the reported
length intact, but the tail contains SRAM-looking pointer bytes and zeroes. The
valid JSON stops at roughly byte 275, which matches the first mbuf capacity in
this setup.

## Affected code

`src/NimBLERemoteValueAttribute.cpp`, read completion:

```cpp
uint16_t data_len = OS_MBUF_PKTLEN(attr->om);
valBuf->append(attr->om->om_data, data_len);
```

In NimBLE-Arduino 2.3.6, `src/NimBLEClient.cpp` notification handling had the
same pattern:

```cpp
uint32_t data_len = OS_MBUF_PKTLEN(event->notify_rx.om);
chr->m_value.setValue(event->notify_rx.om->om_data, data_len);

if (chr->m_notifyCallback != nullptr) {
    chr->m_notifyCallback(chr, event->notify_rx.om->om_data, data_len, !event->notify_rx.indication);
}
```

That older notification path had two exposures: the cached characteristic value
and the callback pointer/length pair. Upstream `master` appears to have moved
this path to append each mbuf segment into the cached value and to pass the
cached contiguous value to the callback.

## Expected behavior

Values spanning multiple mbufs should be flattened through `os_mbuf_copydata`
before being appended, cached, or passed to the callback.

## Suggested fix

For reads, allocate a temporary buffer of `OS_MBUF_PKTLEN(attr->om)` bytes,
call `os_mbuf_copydata(attr->om, 0, data_len, buffer)`, then append that buffer
to `valBuf`.

For 2.3.x notification handling, do the same for `event->notify_rx.om`; use the
contiguous buffer for both `m_value.setValue(...)` and the callback. Current
`master` appears to have addressed this notification part by walking the chain,
so the remaining upstream issue may only be the read callback.

NimBLE-Arduino already uses this pattern elsewhere, for example
`NimBLEL2CAPChannel.cpp` copies chained mbuf data before use.

## Reproduction notes

In a local ESP32-S3 BLE protocol test, an ESP32-S3 Cardputer running
NimBLE-Arduino 2.3.6 as central connected to another ESP32-S3 peripheral. The
link negotiated MTU 387 in the original test, and the peripheral sent a 293-byte
JSON response by notification and also exposed the same value for GATT read.

Both paths failed in the same way on the central:

```text
reread size=293 strlen=279
tail: 62 61 74 74 65 72 8C 5B CF 3F 00 00 00 00 ...
       b  a  t  t  e  r  |--0x3FCF5B8C--|
```

The bytes after the valid JSON tail look like ESP32-S3 internal SRAM addresses,
not transmitted data. A Windows host using its own BLE stack read the same
peripheral payloads correctly, which narrowed the failure to the ESP32 central
library path rather than the peripheral or ATT/MTU negotiation.

As a workaround, the application has reduced its GATT response budget below the
observed mbuf boundary. That avoids the corruption but does not address the
library bug.
