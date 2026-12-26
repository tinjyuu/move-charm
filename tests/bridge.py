import importlib.util
import json
from pathlib import Path

base = Path(__file__).resolve().parents[1] / "muse"
spec = importlib.util.spec_from_file_location("adapter", base / "bridge.py")
adapter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(adapter)


class Port:
    def reset_input_buffer(self):
        pass

    def write(self, data):
        assert data == b"walk 2\n"

    def readline(self):
        return b"MC OK STAND pending=2\n"


for op in ("walk", "status", "stop"):
    definition = json.loads((base / "commands.d" / f"charm.{op}.json").read_text())
    assert definition["exec"][-1] == op
    assert adapter.encode(op, {"cycles": 2} if op == "walk" else {}).startswith(op)
for bad in (0, 4, True, "1\noff", 1.0, None):
    try:
        adapter.encode("walk", {"cycles": bad})
    except ValueError:
        continue
    raise AssertionError(bad)
assert adapter.exchange(Port(), "walk 2")["requires_touch"]
print("PASS: command definitions, argument validation, serial acknowledgement")
