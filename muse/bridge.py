#!/usr/bin/env python3
"""Muse Linux SDK command adapter. Only requests a locally confirmed cycle."""
import json
import os
import sys
import time


def encode(action, args):
    if action == "walk" and set(args) == {"cycles"}:
        n = args["cycles"]
        if type(n) is int and 1 <= n <= 3:
            return f"walk {n}"
    if action in ("stop", "status") and args == {}:
        return action
    raise ValueError("invalid command or arguments")


def exchange(port, command):
    port.reset_input_buffer()
    port.write((command + "\n").encode("ascii"))
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        line = port.readline().decode("ascii", errors="replace").strip()
        if line.startswith("MC ERR "):
            raise ValueError(line)
        if line.startswith("MC OK "):
            return {"status": line[6:], "requires_touch": command.startswith("walk ")}
    raise TimeoutError("CoreP4X did not acknowledge")


def main():
    import serial
    command = encode(sys.argv[1], json.load(sys.stdin))
    device = os.environ.get("CHARM_PORT", "/dev/move-charm")
    with serial.Serial(port=None, baudrate=115200, timeout=0.15,
                       write_timeout=0.3, exclusive=True) as port:
        port.port = device
        port.dtr = True
        port.rts = False
        port.open()
        print(json.dumps(exchange(port, command)))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, IndexError) as exc:
        sys.exit(str(exc))
