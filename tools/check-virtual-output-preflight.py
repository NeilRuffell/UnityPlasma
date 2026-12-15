#!/usr/bin/env python3
"""Verify actual compositor geometry before starting the candidate."""
import json
import pathlib
import sys
p = pathlib.Path(sys.argv[1])
records = [json.loads(line.split("UNITYQT_GEOMETRY ", 1)[1])
           for line in (p / "kwin.log").read_text().splitlines()
           if "UNITYQT_GEOMETRY " in line]
assert len(records) == 1, records
r = records[0]
assert not r["docks"] and not r["fixtures"], r
screens = r["screens"]
assert len(screens) == 2 and {s["name"] for s in screens} == {"Virtual-0", "Virtual-1"}, screens
for s in screens:
    assert (s["x"], s["y"], s["w"], s["h"]) == (1366 if s["name"] == "Virtual-1" else 0, 0, 1366, 768), s
    assert abs(s["scale"] - 1.5) < .01, s
    print(s["name"], "actual geometry and scale", s, "PASS")
print("PASS: actual private virtual topology at 150% before shell startup")
