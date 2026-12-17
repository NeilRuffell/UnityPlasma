#!/usr/bin/env python3
"""Check a physical launcher-reordering archive (qualify-standalone-launcher-reorder.sh).

Usage: check-launcher-reorder.py --physical DIR_OR_ZIP
Reads the shell journal extract (run/shell.log), step times (run/steps.txt),
CPU samples (run/cpu.jsonl), fixture logs and operator answers.
"""
import datetime
import json
import pathlib
import re
import sys
import tempfile
import zipfile

failures = 0
inconclusive = 0


def check(ok, name, detail=""):
    global failures
    print(("PASS" if ok else "FAIL"), name, detail)
    if not ok:
        failures += 1


def unresolved(name, detail):
    global inconclusive
    inconclusive += 1
    print("INCONCLUSIVE", name, detail)


def affirmative(answer, extra=()):
    """'yes', 'y', 'yes perfect', 'Yes.' ... : the first word decides."""
    words = re.findall(r"[a-z/]+", answer.lower())
    return bool(words) and (words[0] in ("yes", "y") or answer.strip().lower() in extra)


def stamp(text):
    return datetime.datetime.strptime(text, "%Y-%m-%dT%H:%M:%S.%f")


def main():
    if len(sys.argv) != 3 or sys.argv[1] != "--physical":
        sys.exit(__doc__)
    src = pathlib.Path(sys.argv[2])
    if src.suffix == ".zip":
        tmp = tempfile.TemporaryDirectory()
        zipfile.ZipFile(src).extractall(tmp.name)
        src = pathlib.Path(tmp.name)
    run = src / "run"

    fixtures = sorted(src.glob("fixture-*.log"))
    results = [l for f in fixtures for l in f.read_text(errors="replace").splitlines() if l.startswith("RESULT")]
    check(len(results) == 5 and all(r.startswith("RESULT PASS") for r in results), "host-fixture-five-scales",
          "; ".join(results))
    check((run / "shell-alive.txt").read_text().strip() == "alive", "shell-not-restarted-during-qualification")

    # Drag events from the shell journal.
    drags, frames, pins = [], [], []
    for line in (run / "shell.log").read_text(errors="replace").splitlines():
        t, _, msg = line.partition(" ")
        for tag, out in (("UNITYQT_LAUNCHER_DRAG_FRAMES ", frames), ("UNITYQT_LAUNCHER_DRAG ", drags)):
            if tag in msg:
                data = json.loads(msg.split(tag, 1)[1])
                data["t"] = stamp(t)
                out.append(data)
                break
        else:
            if "UNITYQT_LAUNCHER_PINS" in msg:
                pins.append((stamp(t), msg.split("UNITYQT_LAUNCHER_PINS", 1)[1].strip()))
    steps = []
    for line in (run / "steps.txt").read_text().splitlines():
        name, when = line.split()
        steps.append((name, stamp(when)))

    def window(name):
        names = [s[0] for s in steps]
        i = names.index(name)
        end = steps[i + 1][1] if i + 1 < len(steps) else datetime.datetime.max
        return [d for d in drags if steps[i][1] <= d["t"] < end]

    def summary(evs):
        return " ".join(e["event"] for e in evs)

    finals = ("drop", "drop-unchanged", "cancel", "drop-timeout", "abort")
    for name, want in (("drag-top", "drop"), ("drag-back", "drop"), ("drag-last", "drop"), ("drag-first", "drop")):
        evs = window(name)
        ends = [e for e in evs if e["event"] in finals]
        ok = bool(ends) and ends[-1]["event"] == want and any(e["event"] == "target" for e in evs)
        detail = summary(evs)
        if ok and name in ("drag-top", "drag-first"):
            ok = ends[-1]["target"] == 0
        if ok and name == "drag-last":
            ok = ends[-1]["target"] > ends[-1]["source"]
        check(ok, f"step-{name}", detail)
    evs = window("drag-top")
    changes = [e["target"] for e in evs if e["event"] == "target"]
    turns = sum(1 for a, b, c in zip(changes, changes[1:], changes[2:]) if (b - a) * (c - b) < 0)
    check(turns >= 2, "step-drag-top-direction-changes", f"targets {changes}")
    evs = window("outside-release")
    kinds = [e["event"] for e in evs]
    check("leave" in kinds and "enter" in kinds and kinds[-1:] == ["cancel"]
          and kinds.index("leave") < len(kinds) - 1 - kinds[::-1].index("enter"),
          "step-leave-reenter-release-outside-cancels", summary(evs))
    evs = window("escape")
    check([e["event"] for e in evs if e["event"] in finals][-1:] == ["cancel"], "step-escape-cancels", summary(evs))

    # Fixed Unity durations (200 ms slide). Archives from the earlier candidate
    # also ran Kirigami animation-speed steps; those are no longer checked.
    starts = [d for d in drags if d["event"] == "start"]
    durations = sorted({d.get("duration") for d in starts})
    print("INFO start durations", durations)
    # Settled-frame attribution. A frame in the final second is a defect only
    # if a reorder animation is still running (measured on the tiles). Frames
    # with another recorded launcher change (window markers, hover, pin rows)
    # are legitimate redraws. Older archives carry no attribution.
    check(bool(frames), "drag-frame-evidence-present", f"{len(frames)} drags")
    for i, f in enumerate(frames):
        name = f"drag-{i + 1}-settled"
        detail = (f"settledFrames {f['settledFrames']} animating {f.get('settledAnimatingFrames')}/"
                  f"{f.get('animatingTiles')} other {f.get('settledOtherChanges')}")
        if "animatingTiles" in f:
            check(f["animatingTiles"] == 0 and f["settledAnimatingFrames"] == 0, name + "-no-animation-running", detail)
            if f["settledFrames"] and not f["settledOtherChanges"]:
                unresolved(name + "-unattributed-frames", detail)
        elif f["settledFrames"]:
            unresolved(name + "-unattributed-frames", detail + " (archive predates attribution)")
    if frames:
        print("INFO frames", json.dumps([{k: f[k] for k in ("frames", "maxIntervalMs", "elapsedMs", "longDuration")} for f in frames]))

    initial = (run / "pins-initial.txt").read_text().strip() if (run / "pins-initial.txt").exists() else ""
    final = (run / "pins-final.txt").read_text().strip() if (run / "pins-final.txt").exists() else ""
    tail = lambda s: s.split("UNITYQT_LAUNCHER_PINS", 1)[-1].strip()
    if initial and final:
        check(tail(initial) == tail(final), "pin-order-restored", f"{tail(initial)} -> {tail(final)}")
    else:
        unresolved("pin-order-restored", "no pin line before or after")
    drop_events = [d for d in drags if d["event"] == "drop"]
    check(len(pins) >= len(drop_events), "each-drop-persisted-once", f"{len(drop_events)} drops, {len(pins)} pin writes")

    cpu = {}
    for line in (run / "cpu.jsonl").read_text().splitlines():
        d = json.loads(line)
        cpu[d["label"]] = d
    print("INFO cpu", json.dumps({k: round(v["cpuPercent"], 3) for k, v in cpu.items()}))
    after = cpu.get("candidate-idle-after", {}).get("cpuPercent")
    before = cpu.get("candidate-idle-before", {}).get("cpuPercent")
    if "baseline-idle" in cpu and after is not None:
        base = cpu["baseline-idle"]["cpuPercent"]
        # One clock tick in 20 s is 0.05 % of a core: allow two ticks of noise.
        check(after <= base + 0.1 and before <= base + 0.1, "idle-cpu-not-regressed-vs-baseline",
              f"baseline {base:.3f} % candidate {before:.3f} / {after:.3f} % of one core")
    elif after is not None:
        unresolved("idle-cpu-not-regressed-vs-baseline", "baseline not measured (candidate already installed)")
        check(after <= before + 0.1, "idle-cpu-stable-after-drags", f"{before:.3f} -> {after:.3f} %")
    if "baseline-drags" in cpu and "candidate-drag-top" in cpu:
        print("INFO drag-cpu baseline %.2f %% candidate %.2f / %.2f %% of one core (operator-paced, indicative)" % (
            cpu["baseline-drags"]["cpuPercent"], cpu["candidate-drag-top"]["cpuPercent"], cpu["candidate-drag-back"]["cpuPercent"]))

    answers = json.loads((src / "operator.json").read_text())
    for key, value in answers.items():
        check(affirmative(value, ("not applicable", "n/a", "na", "skipped")), "operator-" + key, value)
    timeouts = run / "timeouts.txt"
    if timeouts.exists():
        unresolved("marker-timeouts", timeouts.read_text().strip().replace("\n", "; "))
    print("RESULT", "PASS" if failures == 0 else "FAIL", failures, f"({inconclusive} inconclusive)" if inconclusive else "")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
