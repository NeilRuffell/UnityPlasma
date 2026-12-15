#!/usr/bin/env python3
"""Seed the KWin 6.7.5 config store for disposable virtual outputs only."""
import json
import os
from pathlib import Path

env = os.environ
stage = Path(env["UNITYQT_STAGE"]).resolve(strict=True)
config = Path(env["XDG_CONFIG_HOME"]).resolve(strict=True)
evidence = Path(env["UNITYQT_EVIDENCE"]).resolve(strict=True)
assert env["UNITYQT_NATIVE_MENU_GATE"] == "1"
assert env["DBUS_SESSION_BUS_ADDRESS"] != env["UNITY_HOST_BUS"]
assert config == stage / "config" and stage.name.startswith("standalone-")
assert Path(env["XDG_DATA_HOME"]).resolve(strict=True) == stage / "data"
assert env["UNITYQT_TEST_SOCKET"] != env["UNITYQT_HOST_SOCKET"]
assert not Path(env["UNITYQT_TEST_SOCKET"]).exists()
assert "backend=virtual" in (evidence / "compositor-mode.txt").read_text().splitlines()
# EDID-less virtual outputs are matched by connector name.
outputs = [{"connectorName": f"Virtual-{i}", "scale": 1.5, "transform": "Normal"}
           for i in range(2)]
setups = [{"lidClosed": False, "outputs": [
    {"outputIndex": i, "enabled": True, "position": {"x": 1366 * i, "y": 0},
     "priority": i, "replicationSource": ""} for i in range(2)]}]
payload = json.dumps([{"name": "outputs", "data": outputs},
                      {"name": "setups", "data": setups}], indent=2) + "\n"
with (config / "kwinoutputconfig.json").open("x") as stream:
    stream.write(payload)
(evidence / "virtual-output-config-seed.json").write_text(payload)
print("Seeded disposable KWin output configuration for Virtual-0/Virtual-1")
