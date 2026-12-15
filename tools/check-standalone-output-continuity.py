#!/usr/bin/env python3
"""Require stable nested output topology before, during and after shell restart."""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
phases = ("before", "gap", "after")
outputs = {}
for phase in phases:
    lines = (root / phase / "kwin.log").read_text().splitlines()
    records = [json.loads(line.split("UNITYQT_GEOMETRY ", 1)[1])
               for line in lines if "UNITYQT_GEOMETRY " in line]
    assert len(records) == 1, (phase, records)
    screens = records[0]["screens"]
    assert len(screens) == 2 and len({s["name"] for s in screens}) == 2, (phase, screens)
    outputs[phase] = {s["name"]: {k: s[k] for k in ("x", "y", "w", "h", "scale")} for s in screens}
    print(phase, json.dumps(outputs[phase], sort_keys=True))

baseline = outputs["before"]
drift = False
for phase in phases[1:]:
    for name in sorted(set(baseline) | set(outputs[phase])):
        before, current = baseline.get(name), outputs[phase].get(name)
        if before != current:
            print("OUTPUT_DRIFT", phase, name, "before", before, "current", current)
            drift = True
if drift:
    raise SystemExit("BLOCKED: nested output topology changed; fixed-geometry reload gate cannot qualify")
assert all((o["w"], o["h"]) == (1366, 768) and abs(o["scale"] - 1.5) < .01
           for o in baseline.values()), baseline
print("PASS: unchanged two-output geometry and scale across shell-free interval")
