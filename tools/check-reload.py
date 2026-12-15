#!/usr/bin/env python3
"""Validate independent compositor snapshots and shell ownership across reload."""
import json
import pathlib
import sys

def snapshot(log, phase, pid):
    marker = "UNITY_RELOAD_WINDOW "
    rows = [json.loads(line.split(marker, 1)[1])
            for line in log.read_text(errors="replace").splitlines() if marker in line]
    index = {"before": 0, "after": 1}[phase]
    if len(rows) != index + 1:
        raise ValueError(f"Expected {index + 1} fresh compositor snapshots, got {len(rows)}")
    wins = rows[index]
    assert len(wins) == 1, wins
    win = wins[0]
    assert win["pid"] == pid and win["caption"] == "UnityPlasma Preview Test", win
    assert win["id"] and win["id"] not in ("undefined", "null"), win
    assert win["w"] > 0 and win["h"] > 0 and win["output"], win
    return win

def verify(root):
    def read(name):
        return (root / name).read_text().strip()
    before = json.loads(read("before-window.json"))
    after = json.loads(read("after-window.json"))
    assert before == after, (before, after)
    assert read("before-kwin-owner.txt") == read("during-kwin-owner.txt") == read("after-kwin-owner.txt")
    assert read("before-shell-owner.txt") != read("after-shell-owner.txt")
    assert read("before-shell-pid.txt") != read("after-shell-pid.txt")
    assert json.loads(read("before-layout.json")) == json.loads(read("after-layout.json"))
    print("PASS: same compositor D-Bus owner, same fixture PID/window ID/geometry, same panel IDs, new shell owner/PID")

if __name__ == "__main__":
    if sys.argv[1] == "snapshot":
        print(json.dumps(snapshot(pathlib.Path(sys.argv[2]), sys.argv[3], int(sys.argv[4])), indent=2))
    elif sys.argv[1] == "verify":
        verify(pathlib.Path(sys.argv[2]))
    else:
        raise SystemExit("Unknown operation")
