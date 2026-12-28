#!/usr/bin/env python3
"""A stand-in for `pactl` and `systemctl --user`, for Headroom's tests.

Run as pactl or systemctl (by the name it is called as). Both share one JSON
state file, $HEADROOM_FAKE_AUDIO:

    {"default": "<sink name>",
     "sinks":  [{"index", "name", "description", "properties", "generated"}],
     "inputs": [{"index", "sink", "volume", "properties", "generated"}],
     "next": 100,                 # next free index
     "fail_restart": false,       # systemctl restart fails
     "crash_restart": false,      # the shell running systemctl is killed
     "log": [["pactl", ...], ["systemctl", ...]]}

Restarting filter-chain.service reads the configs in
$XDG_CONFIG_HOME/pipewire/filter-chain.conf.d, as PipeWire would: each node a
config makes becomes a sink, or a stream when it plays into one. Restarts give
the nodes new indexes, like the real thing.
"""
import fcntl
import json
import os
import signal
import re
import sys
import time

state_path = os.environ["HEADROOM_FAKE_AUDIO"]


class State:
    def __enter__(self):
        self.lock = open(state_path + ".lock", "a")
        fcntl.flock(self.lock, fcntl.LOCK_EX)
        try:
            with open(state_path) as f:
                self.data = json.load(f)
        except (OSError, ValueError):
            self.data = {}
        self.data.setdefault("sinks", [])
        self.data.setdefault("inputs", [])
        self.data.setdefault("default", "")
        self.data.setdefault("next", 100)
        self.data.setdefault("log", [])
        return self.data

    def __exit__(self, *exc):
        tmp = state_path + ".tmp"
        with open(tmp, "w") as f:
            json.dump(self.data, f, indent=1)
        os.replace(tmp, state_path)
        fcntl.flock(self.lock, fcntl.LOCK_UN)
        self.lock.close()


def read_only():
    try:
        with open(state_path) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {"sinks": [], "inputs": []}


def fail(message):
    print(message, file=sys.stderr)
    return 1


def sink_by_name(state, name):
    return next((s for s in state["sinks"] if s["name"] == name), None)


# --------------------------------------------------------------------------
# pactl

def pactl(args):
    with State() as state:
        state["log"].append(["pactl"] + args)

    if args[:3] == ["-f", "json", "list"]:
        state = read_only()
        if args[3] == "sinks":
            out = [{"index": s["index"], "name": s["name"], "description": s.get("description", s["name"]),
                    "properties": s.get("properties", {})} for s in state["sinks"]]
        else:
            out = [{"index": i["index"], "sink": i["sink"],
                    "volume": {"front-left": {"value_percent": "%d%%" % i.get("volume", 100)}},
                    "properties": i.get("properties", {})} for i in state["inputs"]]
        print(json.dumps(out))
        return 0

    command = args[0] if args else ""
    if command == "get-default-sink":
        print(read_only().get("default", ""))
        return 0

    if command == "set-default-sink":
        with State() as state:
            if not sink_by_name(state, args[1]):
                return fail("Failure: No such entity")
            state["default"] = args[1]
        return 0

    if command == "set-sink-input-volume":
        with State() as state:
            stream = next((i for i in state["inputs"] if str(i["index"]) == args[1]), None)
            if not stream:
                return fail("Failure: No such entity")
            stream["volume"] = int(args[2].rstrip("%"))
        return 0

    if command == "move-sink-input":
        # A busy sound server: the move lands a while after it's asked for
        delay = read_only().get("slowMoves", 0)
        if delay:
            time.sleep(delay)
        with State() as state:
            stream = next((i for i in state["inputs"] if str(i["index"]) == args[1]), None)
            sink = sink_by_name(state, args[2])
            if not stream or not sink:
                return fail("Failure: No such entity")
            stream["sink"] = sink["index"]
        return 0

    if command == "subscribe":
        return subscribe()

    return fail("fake pactl: unsupported command %s" % args)


def subscribe():
    """Prints an event for every stream and sink that comes or goes."""
    def snapshot():
        state = read_only()
        return ({i["index"] for i in state.get("inputs", [])}, {s["index"] for s in state.get("sinks", [])})

    inputs, sinks = snapshot()
    parent = os.getppid()
    while True:
        time.sleep(0.05)
        # The program under test is gone (a test that crashed or never quit):
        # don't stay behind, polling forever
        if os.getppid() != parent:
            return 0
        new_inputs, new_sinks = snapshot()
        for kind, old, new in (("sink-input", inputs, new_inputs), ("sink", sinks, new_sinks)):
            for index in sorted(new - old):
                print("Event 'new' on %s #%d" % (kind, index), flush=True)
            for index in sorted(old - new):
                print("Event 'remove' on %s #%d" % (kind, index), flush=True)
        inputs, sinks = new_inputs, new_sinks


# --------------------------------------------------------------------------
# systemctl --user

TOKEN = re.compile(r'(node\.description|node\.name|target\.object)\s*=\s*"((?:[^"\\]|\\.)*)"')


def conf_dir():
    base = os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config")
    return os.path.join(base, "pipewire", "filter-chain.conf.d")


def rebuild(state):
    """Makes the nodes the filter-chain configs describe, with new indexes."""
    state["sinks"] = [s for s in state["sinks"] if not s.get("generated")]
    state["inputs"] = [i for i in state["inputs"] if not i.get("generated")]

    folder = conf_dir()
    names = sorted(os.listdir(folder)) if os.path.isdir(folder) else []
    pending = []  # (stream, target name)
    for name in names:
        if not name.endswith(".conf"):
            continue
        with open(os.path.join(folder, name)) as f:
            text = f.read()
        description = ""
        last_stream = None
        for key, value in TOKEN.findall(text):
            if key == "node.description":
                description = value
            elif key == "node.name":
                index = state["next"]
                state["next"] += 1
                if value.startswith("effect_output.") or value.endswith("-output"):
                    last_stream = {"index": index, "sink": -1, "volume": 100, "generated": True,
                                   "properties": {"node.name": value, "media.name": description}}
                    state["inputs"].append(last_stream)
                    pending.append([last_stream, ""])
                else:
                    state["sinks"].append({"index": index, "name": value, "description": description, "generated": True,
                                           "properties": {"node.name": value}})
            elif key == "target.object" and last_stream is not None:
                pending[-1][1] = value

    hardware = [s for s in state["sinks"] if not s.get("generated")]
    for stream, target in pending:
        sink = sink_by_name(state, target) if target else None
        if sink is None and hardware:
            sink = hardware[0]
        stream["sink"] = sink["index"] if sink else -1

    # A default that went away falls back to the first real output
    if state["default"] and not sink_by_name(state, state["default"]):
        state["default"] = hardware[0]["name"] if hardware else ""


def systemctl(args):
    with State() as state:
        state["log"].append(["systemctl"] + args)
        words = [a for a in args if not a.startswith("--")]
        if not words or words[-1] != "filter-chain.service":
            return fail("fake systemctl: unsupported %s" % args)
        if words[0] == "restart":
            if state.get("crash_restart"):
                # The shell that runs systemctl for Headroom dies
                state["log"].append(["crash"])
                os.kill(os.getppid(), signal.SIGKILL)
                return 1
            if state.get("fail_restart"):
                return fail("Failed to restart filter-chain.service: Unit filter-chain.service not found.")
            state["restarts"] = state.get("restarts", 0) + 1
            rebuild(state)
        elif words[0] != "enable":
            return fail("fake systemctl: unsupported %s" % args)
    return 0


if __name__ == "__main__":
    tool = os.path.basename(sys.argv[0])
    sys.exit(systemctl(sys.argv[1:]) if tool == "systemctl" else pactl(sys.argv[1:]))
