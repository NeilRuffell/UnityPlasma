#!/usr/bin/env python3
import json
import os
import pathlib
import sys
# Record actual environment; do not rewrite it.
record = {k: os.environ.get(k) for k in ("XDG_CONFIG_HOME", "XDG_DATA_HOME",
    "DBUS_SESSION_BUS_ADDRESS", "WAYLAND_DISPLAY", "LD_PRELOAD", "UNITYPLASMA_CONFIG_INIT")}
# Check bus without retaining its address in the archive.
record["DBUS_SESSION_BUS_ADDRESS"] = __import__("hashlib").sha256(
    (record["DBUS_SESSION_BUS_ADDRESS"] or "").encode()).hexdigest()
with pathlib.Path(sys.argv[1]).open("x") as out:
    json.dump(record, out, indent=2)
