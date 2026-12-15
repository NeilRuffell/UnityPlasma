#!/usr/bin/env python3
import hashlib,json,os,pathlib,re
root = pathlib.Path(os.environ["XDG_CONFIG_HOME"])
evidence = pathlib.Path(os.environ["UNITY_EVIDENCE"]) / "namespace"
(evidence / "stock-after.ini").write_bytes((root / "plasmashellrc").read_bytes())
assert (evidence / "stock-after.ini").read_bytes() == (evidence / "stock-before.ini").read_bytes()
config = (root / "unityplasma-shellrc").read_text()
(evidence / "unity-shellrc").write_text(config)
layout = json.loads((evidence.parent / "reload/after-layout.json").read_text())
ids = {r[k] for r in layout for k in ("panel", "launcher")}
groups = set(map(int, re.findall(r"^\[PlasmaViews\]\[Panel (\d+)\](?:\[.*\])?$", config, re.M)))
assert ids <= groups, (ids, groups)
assert len(re.findall(r"^shell=org\.unityplasma\.desktop$",config,re.M)) >= len(ids), config
assert not (root / "plasma-org.kde.plasma.desktop-appletsrc").exists()
record = json.loads((evidence / "launched-environment.json").read_text())
for k in ("XDG_CONFIG_HOME", "XDG_DATA_HOME", "WAYLAND_DISPLAY"):
    assert record[k] == os.environ.get(k), (k,record[k],os.environ.get(k))
assert record["DBUS_SESSION_BUS_ADDRESS"] == hashlib.sha256(os.environ["DBUS_SESSION_BUS_ADDRESS"].encode()).hexdigest()
for k in ("LD_PRELOAD", "UNITYPLASMA_CONFIG_INIT"):
    assert record[k] is None, (k,record[k])
print("PASS: stock panel settings byte-identical; separate Unity panel groups; Dash launch inherits normal disposable config/data/bus/socket without preload")
