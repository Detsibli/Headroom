#!/usr/bin/env python3
"""A stand-in for HeadsetControl, for Headroom's tests.

It answers like `headsetcontrol --timeout 500 -o json` from a JSON state file
($HEADROOM_FAKE_HEADSET) the test writes, and appends every setting it is asked
to apply to <state>.log, one JSON list of arguments per run.

State: {"devices": [...headsetcontrol device objects...],
        "mode": "ok" | "badjson" | "notobject" | "empty" | "fail",
        "connected": true}
"""
import json
import os
import sys

state_path = os.environ.get("HEADROOM_FAKE_HEADSET", "")


def load():
    try:
        with open(state_path) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {"devices": []}


def main():
    args = sys.argv[1:]
    state = load()

    if "--connected" in args:
        print("true" if state.get("connected", bool(state.get("devices"))) else "false")
        return 0

    # Everything but the read options is a setting to apply
    settings = []
    i = 0
    while i < len(args):
        if args[i] in ("--timeout", "-o", "--output"):
            i += 2
            continue
        settings.append(args[i])
        i += 1
    if settings:
        with open(state_path + ".log", "a") as log:
            log.write(json.dumps(settings) + "\n")

    mode = state.get("mode", "ok")
    if mode == "badjson":
        print("{ this is not json")
        return 0
    if mode == "notobject":
        print("[1, 2, 3]")
        return 0
    if mode == "empty":
        return 0
    if mode == "fail":
        print("hid error", file=sys.stderr)
        return 1

    devices = []
    for device in state.get("devices", []):
        device = dict(device)
        # A run that changes settings reports no readings, like the real one
        if settings:
            device.pop("battery", None)
            device.pop("chatmix", None)
        devices.append(device)

    print(json.dumps({
        "name": "HeadsetControl",
        "version": "4.3.0",
        "api_version": "1.9",
        "hidapi_version": "0.15.0",
        "device_count": len(devices),
        "devices": devices,
    }))
    return 0


if __name__ == "__main__":
    sys.exit(main())
