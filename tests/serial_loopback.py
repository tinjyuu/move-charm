"""Run the real command process against a virtual serial port on macOS/Linux."""
import os
import pty
import select
import subprocess
import sys
from pathlib import Path

master, slave = pty.openpty()
env = dict(os.environ, CHARM_PORT=os.ttyname(slave))
bridge = Path(__file__).resolve().parents[1] / "muse/bridge.py"
for action, payload, expected in [
    ("walk", b'{"cycles":2}', b"walk 2\n"),
    ("stop", b"{}", b"stop\n"),
    ("status", b"{}", b"status\n"),
]:
    p = subprocess.Popen([sys.executable, str(bridge), action], env=env,
                         stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    p.stdin.write(payload)
    p.stdin.close()
    assert select.select([master], [], [], 3)[0]
    assert os.read(master, 256) == expected
    os.write(master, b"MC OK STAND unit=0 calibrated=0 live=0 pending=0\n")
    assert p.wait(timeout=3) == 0
    assert b"STAND" in p.stdout.read()
print("PASS: walk, stop, status over pseudo-terminal")
