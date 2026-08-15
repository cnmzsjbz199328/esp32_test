#!/usr/bin/env python3
"""Hardware regression runner for the Ecosystem BLE protocol v0.3.

Requires Python 3.10+ and ``pip install -r tools/requirements-ble.txt``.
Run with one powered ECO node advertising nearby, for example:
    py -3 tools/ble_protocol_regression.py --name ECO-lcd_085

With several nodes on air, ``--name`` cannot discriminate between them because
Windows omits the GAP local name even on an active scan.  Select by address and
assert the identity that answers:
    py -3 tools/ble_protocol_regression.py --address AA:BB:.. --expect-type geek
"""

import argparse
import asyncio
import json
import sys
from collections.abc import Callable

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakError

SERVICE_UUID = "7e0d0001-7b83-4b74-9d5c-6b5851120001"
INFO_UUID = "7e0d0002-7b83-4b74-9d5c-6b5851120001"
COMMAND_UUID = "7e0d0003-7b83-4b74-9d5c-6b5851120001"
RESPONSE_UUID = "7e0d0004-7b83-4b74-9d5c-6b5851120001"
STATE_UUID = "7e0d0005-7b83-4b74-9d5c-6b5851120001"
MAX_MESSAGE_BYTES = 256


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


async def wait_for(queue: asyncio.Queue[dict], predicate: Callable[[dict], bool], timeout: float = 3.0) -> dict:
    while True:
        response = await asyncio.wait_for(queue.get(), timeout)
        if predicate(response):
            return response


async def run(args: argparse.Namespace) -> None:
    print(f"Scanning up to {args.scan_seconds}s for {SERVICE_UUID}...")
    devices = await BleakScanner.discover(timeout=args.scan_seconds, return_adv=True)
    candidates = []
    for device, advertisement in devices.values():
        if SERVICE_UUID.lower() in {uuid.lower() for uuid in advertisement.service_uuids}:
            candidates.append(device)
    if args.address:
        address = args.address.upper()
        candidates = [device for device in candidates if device.address.upper() == address]
    elif args.name:
        named = [device for device in candidates if device.name and args.name.lower() in device.name.lower()]
        # Windows may omit the GAP local name even when an active scan sees the
        # advertised service UUID.  A unique ECO service candidate is still a
        # safe target; its identity is verified from device_info after connect.
        if named:
            candidates = named
        elif candidates:
            print("Warning: no advertised local name; selecting by service UUID")
    require(len(candidates) == 1, f"expected exactly one target, found {[device.name for device in candidates]}")
    device = candidates[0]
    print(f"Target: {device.name} ({device.address})")

    notifications: asyncio.Queue[dict] = asyncio.Queue()
    state_notifications: asyncio.Queue[dict] = asyncio.Queue()

    def on_response(_: int, payload: bytearray) -> None:
        try:
            response = json.loads(payload.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as error:
            notifications.put_nowait({"_invalid": str(error)})
        else:
            print("<-", response)
            notifications.put_nowait(response)

    def on_state(_: int, payload: bytearray) -> None:
        try:
            state = json.loads(payload.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as error:
            state = {"_invalid": str(error)}
        else:
            print("<- STATE", state)
        state_notifications.put_nowait(state)

    async with BleakClient(device) as client:
        require(client.is_connected, "GATT connection failed")
        print(f"Negotiated MTU: {client.mtu_size}")
        info = json.loads(bytes(await client.read_gatt_char(INFO_UUID)).decode("utf-8"))
        print("INFO", info)
        require(info.get("v") == 1, "device_info v must be 1")
        for field in ("id", "type", "firmware", "capabilities"):
            require(field in info, f"device_info missing {field}")
        require("name" not in info, "device_info name is redundant in v0.2 wire format")
        require(isinstance(info["capabilities"], list), "capabilities must be an array")
        if args.expect_type:
            require(
                info["type"] == args.expect_type,
                f"expected board type {args.expect_type}, connected to {info['type']}",
            )
        await client.start_notify(RESPONSE_UUID, on_response)
        await client.start_notify(STATE_UUID, on_state)

        async def write_and_expect(
            payload: bytes, predicate: Callable[[dict], bool], label: str, gatt_response: bool = True
        ) -> None:
            print("->", label, payload[:80])
            await client.write_gatt_char(COMMAND_UUID, payload, response=gatt_response)
            await wait_for(notifications, predicate, timeout=args.response_timeout)
            stored_response = bytes(await client.read_gatt_char(RESPONSE_UUID))
            print(f"{label} stored response: {len(stored_response)} bytes")
            require(
                len(stored_response) <= MAX_MESSAGE_BYTES,
                f"{label} response is {len(stored_response)} bytes, over the {MAX_MESSAGE_BYTES} budget",
            )

        await write_and_expect(
            b'{"v":1,"rid":101,"op":"sys.ping"}',
            lambda item: item.get("rid") == 101 and item.get("ok") is True and item.get("code") == "OK" and item.get("body", {}).get("message") == "pong",
            "sys.ping",
        )
        await write_and_expect(
            b'{"v":1,"rid":102,"op":"sys.info"}',
            lambda item: item.get("rid") == 102 and item.get("ok") is True and item.get("body", {}).get("id") == info["id"],
            "sys.info",
        )
        # sys.info is the largest response and grows with the board's
        # capability list, so it is the one that decides whether the budget
        # holds.  Read the characteristic rather than trusting the
        # notification: a notification is capped at MTU-3 and would hide an
        # oversized payload by silently truncating it.
        stored = bytes(await client.read_gatt_char(RESPONSE_UUID))
        print(f"sys.info stored response: {len(stored)} bytes")
        require(
            len(stored) <= MAX_MESSAGE_BYTES,
            f"sys.info response is {len(stored)} bytes, over the {MAX_MESSAGE_BYTES} budget",
        )

        await write_and_expect(
            b'{"v":1,"rid":106,"op":"state.get"}',
            lambda item: item.get("rid") == 106
            and item.get("ok") is True
            and item.get("code") == "OK"
            and isinstance(item.get("body", {}).get("uptime_ms"), int),
            "state.get",
        )
        if "display" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":107,"op":"ui.message","message":"ble regression v0.3"}',
                lambda item: item.get("rid") == 107 and item.get("ok") is True and item.get("code") == "OK",
                "ui.message",
            )
            await write_and_expect(
                b'{"v":1,"rid":108,"op":"display.clear"}',
                lambda item: item.get("rid") == 108 and item.get("ok") is True and item.get("code") == "OK",
                "display.clear",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":107,"op":"ui.message","message":"ble regression v0.3"}',
                lambda item: item.get("rid") == 107
                and item.get("ok") is False
                and item.get("code") == "UNSUPPORTED",
                "ui.message unsupported",
            )

        expected_led_code = "OK" if "led.rgb" in info["capabilities"] else "UNSUPPORTED"
        await write_and_expect(
            b'{"v":1,"rid":109,"op":"led.set","r":8,"g":0,"b":24}',
            lambda item: item.get("rid") == 109
            and item.get("code") == expected_led_code
            and item.get("ok") is (expected_led_code == "OK"),
            "led.set",
        )
        await write_and_expect(
            b'{"v":1,"rid":110,"op":"led.set","r":999,"g":0,"b":0}',
            lambda item: item.get("rid") == 110
            and item.get("ok") is False
            and item.get("code") == "BAD_REQUEST",
            "led.set bad request",
        )
        await wait_for(
            state_notifications,
            lambda item: item.get("rid") == 0
            and item.get("ok") is True
            and item.get("code") == "STATE"
            and isinstance(item.get("body", {}).get("uptime_ms"), int),
            timeout=7.0,
        )
        await write_and_expect(
            b'{"v":1,"rid":103,"op":"sys.missing"}',
            lambda item: item.get("rid") == 103 and item.get("ok") is False and item.get("code") == "UNKNOWN_COMMAND",
            "unknown command",
        )
        await write_and_expect(
            b'{"v":2,"rid":104,"op":"sys.ping"}',
            lambda item: item.get("rid") == 104 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "unsupported version",
        )
        await write_and_expect(
            b'{"v":1,"rid":0,"op":"sys.ping"}',
            lambda item: item.get("rid") == 0 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "zero request ID",
        )
        await write_and_expect(
            b'{"v":1,"rid":105}',
            lambda item: item.get("rid") == 105 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "missing operation",
        )
        await write_and_expect(
            b"{not-json",
            lambda item: item.get("rid") == 0 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "invalid JSON",
        )
        await write_and_expect(
            b"x" * (MAX_MESSAGE_BYTES + 1),
            lambda item: item.get("rid") == 0 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "oversized message",
        )
        await write_and_expect(
            b'{"v":1,"rid":111,"op":"device.reboot"}',
            lambda item: item.get("rid") == 111 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "device.reboot missing confirm",
        )
        await write_and_expect(
            b'{"v":1,"rid":112,"op":"device.poweroff"}',
            lambda item: item.get("rid") == 112 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "device.poweroff missing confirm",
        )


        # v0.4 command malformed input checks
        await write_and_expect(
            b'{"v":1,"rid":120,"op":"input.key","key":"invalid_key","event":"press"}',
            lambda item: item.get("rid") == 120 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "input.key invalid key",
        )
        await write_and_expect(
            b'{"v":1,"rid":121,"op":"input.text","session":""}',
            lambda item: item.get("rid") == 121 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "input.text missing session",
        )
        await write_and_expect(
            b'{"v":1,"rid":122,"op":"input.imu"}',
            lambda item: item.get("rid") == 122 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "input.imu missing payload",
        )
        await write_and_expect(
            b'{"v":1,"rid":123,"op":"config.wifi.set"}',
            lambda item: item.get("rid") == 123 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "config.wifi.set missing ssid",
        )
        await write_and_expect(
            b'{"v":1,"rid":124,"op":"config.volume.set","volume":150}',
            lambda item: item.get("rid") == 124 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "config.volume.set out of range",
        )
        await write_and_expect(
            b'{"v":1,"rid":125,"op":"config.brightness.set","brightness":-1}',
            lambda item: item.get("rid") == 125 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "config.brightness.set out of range",
        )

        # v0.4 capability-gated valid command tests.  Unsupported valid
        # commands must return UNSUPPORTED after the malformed cases above
        # have proven BAD_REQUEST wins for invalid payloads.
        # "action" was removed from the v2.0 standard key set (roadmap SS2.2); it
        # must be rejected as BAD_REQUEST regardless of input.remote.key support,
        # since the key-name check runs before the capability gate.
        await write_and_expect(
            b'{"v":1,"rid":129,"op":"input.key","key":"action","event":"press"}',
            lambda item: item.get("rid") == 129 and item.get("ok") is False and item.get("code") == "BAD_REQUEST",
            "input.key deprecated action rejected",
        )
        if "input.remote.key" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":130,"op":"input.key","key":"up","event":"press"}',
                lambda item: item.get("rid") == 130 and item.get("ok") is True and item.get("code") == "OK",
                "input.key valid up (write-without-response)",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":130,"op":"input.key","key":"up","event":"press"}',
                lambda item: item.get("rid") == 130 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "input.key unsupported",
            )
        if "input.remote.key" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":133,"op":"input.key","key":"backspace","event":"press"}',
                lambda item: item.get("rid") == 133 and item.get("ok") is True and item.get("code") == "OK",
                "input.key valid backspace",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":133,"op":"input.key","key":"backspace","event":"press"}',
                lambda item: item.get("rid") == 133 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "input.key backspace unsupported",
            )
        if "input.remote.text" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":131,"op":"input.text","session":"wifi.ssid","text":"TestAP","final":false}',
                lambda item: item.get("rid") == 131 and item.get("ok") is True and item.get("code") == "OK",
                "input.text session step",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":131,"op":"input.text","session":"wifi.ssid","text":"TestAP","final":false}',
                lambda item: item.get("rid") == 131 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "input.text unsupported",
            )
        if "input.remote.imu" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":134,"op":"input.imu","seq":1,"ax":0,"ay":0,"az":1000,"gx":0,"gy":0,"gz":0}',
                lambda item: item.get("rid") == 134 and item.get("ok") is True and item.get("code") == "OK",
                "input.imu valid sample",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":134,"op":"input.imu","seq":1,"ax":0,"ay":0,"az":1000,"gx":0,"gy":0,"gz":0}',
                lambda item: item.get("rid") == 134 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "input.imu unsupported",
            )
        if "config.wifi" not in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":135,"op":"config.wifi.set","ssid":"RegressionAP","password":"not-a-secret"}',
                lambda item: item.get("rid") == 135 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "config.wifi.set unsupported",
            )
        if "config.volume" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":132,"op":"config.volume.set","volume":60}',
                lambda item: item.get("rid") == 132 and item.get("ok") is True and item.get("code") == "OK",
                "config.volume.set valid",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":132,"op":"config.volume.set","volume":60}',
                lambda item: item.get("rid") == 132 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "config.volume.set unsupported",
            )
        if "config.brightness" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":133,"op":"config.brightness.set","brightness":80}',
                lambda item: item.get("rid") == 133 and item.get("ok") is True and item.get("code") == "OK",
                "config.brightness.set valid",
            )
        else:
            await write_and_expect(
                b'{"v":1,"rid":133,"op":"config.brightness.set","brightness":80}',
                lambda item: item.get("rid") == 133 and item.get("ok") is False and item.get("code") == "UNSUPPORTED",
                "config.brightness.set unsupported",
            )

        # AC-2/AC-3: command must accept Write Without Response (the mode the
        # Cardputer controller actually uses for input.* traffic since F3) and
        # still be processed identically to a Write Request.
        if "input.remote.key" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":140,"op":"input.key","key":"down","event":"press"}',
                lambda item: item.get("rid") == 140 and item.get("ok") is True and item.get("code") == "OK",
                "input.key write-without-response",
                gatt_response=False,
            )
        if "input.remote.text" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":141,"op":"input.text","session":"wifi.ssid","text":"WNRTest","final":false}',
                lambda item: item.get("rid") == 141 and item.get("ok") is True and item.get("code") == "OK",
                "input.text write-without-response",
                gatt_response=False,
            )
        if "input.remote.imu" in info["capabilities"]:
            await write_and_expect(
                b'{"v":1,"rid":142,"op":"input.imu","seq":2,"ax":0,"ay":0,"az":1000,"gx":0,"gy":0,"gz":0}',
                lambda item: item.get("rid") == 142 and item.get("ok") is True and item.get("code") == "OK",
                "input.imu write-without-response",
                gatt_response=False,
            )

        if args.reboot:
            await write_and_expect(
                b'{"v":1,"rid":112,"op":"device.reboot","confirm":true}',
                lambda item: item.get("rid") == 112 and item.get("ok") is True and item.get("code") == "OK",
                "device.reboot confirm",
            )
            print("Node confirmed device.reboot, expect connection drop.")
        await client.stop_notify(RESPONSE_UUID)
        await client.stop_notify(STATE_UUID)

    print("PASS: BLE protocol v0.4 regression")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--name", help="case-insensitive substring of the advertised ECO name")
    parser.add_argument("--address", help="BLE address of the target; use when multiple ECO nodes advertise")
    parser.add_argument(
        "--expect-type",
        help="assert device_info type, for example lcd_085; pair with --address because "
        "Windows often omits the advertised local name",
    )
    parser.add_argument("--scan-seconds", type=float, default=8.0)
    parser.add_argument(
        "--response-timeout",
        type=float,
        default=3.0,
        help="per-command response wait timeout in seconds; raise for boards with slow "
        "blocking operations (e.g. epaper_154's full-panel refresh can run ~2s)",
    )
    parser.add_argument("--reboot", action="store_true", help="test device.reboot with confirm:true (will cause node restart)")
    args = parser.parse_args()
    try:
        asyncio.run(run(args))
    except (AssertionError, asyncio.TimeoutError, BleakError, OSError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
