#!/usr/bin/env python3
"""Check launcher virtual-desktop isolation evidence.

Nested mode (directory from tools/cloud-verify/nested-launcher-desktops.sh):
  run/steps.txt       NAME TIME EXPECTED ("<desktop index>:<app>=<count>,...")
  run/shell.log       UNITYQT_LAUNCHER_DESKTOP {json} lines with wall-clock times
  run/state-final.json KWin's desktop ids in order
For each step the launcher's settled state before the next step must equal the
expectation, on the expected KWin desktop, and the first matching line after the
step is reported as the update latency.
Physical mode (--physical DIR): same files produced by qualify-standalone-launcher-desktops.sh;
only the fixture applications are compared (the operator's own windows and pins
are ignored), and operator.json answers must all be "yes".
"""
import datetime, json, pathlib, re, sys

FIXTURE = "app:org.unityqt."
LINE = re.compile(r"^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}) .*UNITYQT_LAUNCHER_DESKTOP (\{.*\})\s*$")

FIXTURE_NAMES = {"alpha", "bravo", "charlie", "delta"}

def ts(s):
    return datetime.datetime.strptime(s, "%Y-%m-%dT%H:%M:%S.%f")

def short(group):
    # app:org.unityqt.alpha -> alpha ; pin:firefox -> pin:firefox
    if group.startswith("app:org.unityqt."):
        return group[len("app:org.unityqt."):]
    return group

def parse_expect(spec):
    if not spec:
        return None
    index, _, groups = spec.partition(":")
    want = {}
    for item in filter(None, groups.split(",")):
        k, _, v = item.partition("=")
        want[k] = int(v)
    return int(index), want

def main():
    args = sys.argv[1:]
    physical = bool(args) and args[0] == "--physical"
    if physical:
        args = args[1:]
    if len(args) != 1:
        print("usage: check-launcher-desktops.py [--physical] DIR"); return 2
    root = pathlib.Path(args[0])
    run = root / "run" if (root / "run").is_dir() else root
    states = []
    for line in (run / "shell.log").read_text(errors="replace").splitlines():
        m = LINE.match(line)
        if m:
            states.append((ts(m[1]), json.loads(m[2])))
    # One launcher per output: judge the launcher that shows the fixture windows.
    outputs = [s.get("output") for _, s in states if any(k.startswith(FIXTURE) for k in s.get("groups", {}))]
    if outputs:
        states = [(t, s) for t, s in states if s.get("output") == outputs[0]]
    final = json.loads((run / "state-final.json").read_text())
    ids = final["desktops"]
    steps = []
    for line in (run / "steps.txt").read_text().splitlines():
        parts = line.split(" ", 2)
        steps.append((parts[0], ts(parts[1]), parts[2] if len(parts) > 2 else ""))
    results, failures = [], 0
    for i, (name, start, spec) in enumerate(steps):
        exp = parse_expect(spec)
        if exp is None:
            continue
        end = steps[i + 1][1] if i + 1 < len(steps) else datetime.datetime.max
        index, want = exp
        window = [(t, s) for t, s in states if t < end]
        settled = window[-1][1] if window else None
        groups = {short(k): v for k, v in (settled or {}).get("groups", {}).items()}
        if physical:  # the operator's own windows and pins are not part of the expectation
            groups = {k: v for k, v in groups.items() if k in FIXTURE_NAMES}
        ok = settled is not None and settled.get("desktop") == ids[index] and groups == want
        latency = None
        for t, s in states:
            if start <= t < end and s.get("desktop") == ids[index] and \
                    {short(k): v for k, v in s.get("groups", {}).items() if not physical or short(k) in FIXTURE_NAMES} == want:
                latency = round((t - start).total_seconds() * 1000)
                break
        failures += not ok
        results.append({"step": name, "ok": ok, "expected_desktop": ids[index], "expected": want,
                        "settled": settled, "first_match_ms_after_step": latency})
        print(f"{'PASS' if ok else 'FAIL'} {name} desktop={index} expected={want} settled={groups} "
              f"first_match_ms={latency}")
    log = (run / "shell.log").read_text(errors="replace")
    alive = (run / "shell-alive.txt").read_text().strip() if (run / "shell-alive.txt").exists() else "unknown"
    extra = {
        "protocol_bound": "UNITYQT_DESKTOP_PROTOCOL_BOUND" in log,
        "window_protocol_disconnected": "UNITYQT_WINDOW_PROTOCOL_DISCONNECTED" in log,
        "shell_alive_at_end": alive,
        "desktop_state_lines": log.count("UNITYQT_DESKTOP_STATE"),
        "launcher_lines": len(states),
    }
    for k, v in extra.items():
        print(f"INFO {k}={v}")
    if physical:
        answers = json.loads((root / "operator.json").read_text()) if (root / "operator.json").exists() else {}
        extra["operator"] = answers
        for k, v in answers.items():
            ok = v.strip().lower() in ("y", "yes")
            print(f"{'PASS' if ok else 'FAIL'} operator-{k} {v!r}")
            failures += not ok
        if not answers:
            failures += 1
            print("FAIL operator-answers-missing")
    if not extra["protocol_bound"] or extra["window_protocol_disconnected"] or alive != "alive":
        failures += 1
        print("FAIL shell-health")
    (root / "check-launcher-desktops.json").write_text(json.dumps({"results": results, **extra}, indent=2, default=str) + "\n")
    print(f"RESULT {'PASS' if not failures else 'FAIL'} failures={failures}")
    return 1 if failures else 0

if __name__ == "__main__":
    sys.exit(main())
