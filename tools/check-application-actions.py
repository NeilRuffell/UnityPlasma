#!/usr/bin/env python3
"""Check a qualify-standalone-application-actions.sh evidence directory.

Usage: check-application-actions.py --physical DIR

Evidence levels are reported separately: fixture (host offscreen, five scales),
journal (shell markers from the live session) and operator (answers).
Answers are decided on their first word ("yes perfect" is yes; "skipped" is a
skip). A skipped live step is reported as SKIP, never as PASS.
"""
import json
import pathlib
import re
import sys

results = []


def report(status, name, detail=""):
    results.append(status)
    print(f"{status} {name} {detail}".rstrip())


def first_word(answer):
    words = re.findall(r"[a-z]+", answer.lower())
    return words[0] if words else ""


def quicklists(lines):
    for line in lines:
        m = re.search(r"UNITYQT_QUICKLIST_(OPEN|UPDATE) (\{.*\})$", line)
        if m:
            try:
                yield json.loads(m.group(2))
            except json.JSONDecodeError:
                continue


def activations(lines):
    out = []
    for i, line in enumerate(lines):
        m = re.search(r'UNITYQT_APPLICATION_ACTION_ACTIVATE "([^"]*)" "([^"]*)" (true|false)', line)
        if m:
            out.append((i, m.group(1), m.group(2), m.group(3) == "true"))
    return out


def launched_after(lines, index, tag):
    for line in lines[index + 1:index + 40]:
        if tag in line:
            return '"started"' in line or line.rstrip().endswith("started")
    return False


def physical(d):
    fixture_logs = sorted(d.glob("fixture-*.log"))
    scales = [p for p in fixture_logs if re.match(r"fixture-[0-9.]+\.log$", p.name)]
    passed = [p for p in scales if re.search(r"^RESULT PASS", p.read_text(errors="replace"), re.M)]
    skipped_audio = [p for p in scales if "SKIP audio" in p.read_text(errors="replace")]
    report("PASS" if len(scales) == 5 and len(passed) == 5 else "FAIL", "fixture-five-scales",
           f"{len(passed)}/{len(scales)} RESULT PASS")
    if skipped_audio:
        report("SKIP", "fixture-audio", "no pulseaudio daemon on the host; Mute is covered by the live steps")
    caps = (d / "capabilities.txt").read_text(errors="replace") if (d / "capabilities.txt").exists() else ""
    for name, needle in (("recent-documents-built-in", "PlasmaActivitiesStats"),
                         ("audio-streams-built-in", "PulseAudioQt"),
                         ("plasma-mpris-module-installed", "mpris/qmldir"),
                         ("media-model-staged", "LauncherMediaPlayers.qml")):
        ok = needle in caps and "No such file" not in "".join(l for l in caps.splitlines() if needle in l)
        report("PASS" if ok else "FAIL", name)
    alive = (d / "run/shell-alive.txt").read_text().strip() if (d / "run/shell-alive.txt").exists() else ""
    report("PASS" if alive == "alive" else "FAIL", "shell-not-restarted", alive)

    lines = (d / "run/shell.log").read_text(errors="replace").splitlines() if (d / "run/shell.log").exists() else []
    target = (d / "target.txt").read_text().strip() if (d / "target.txt").exists() else "all"
    if target != "all":
        report("INFO", "targeted-run", target)

    # Activity manager: the shell must leave the daemon with a listed current activity.
    st = json.loads((d / "activity-state.json").read_text()) if (d / "activity-state.json").exists() else None
    if st is None:
        report("FAIL", "activity-state-recorded")
    else:
        cur, listed = st.get("daemonCurrent"), st.get("daemonActivities")
        ok = isinstance(cur, str) and cur and not cur.startswith("error") and isinstance(listed, list) and cur in listed
        report("PASS" if ok else "FAIL", "activity-daemon-current-valid", f"current={cur!r} activities={listed}")
        saved = st.get("savedCurrent")
        report("PASS" if saved == cur else "FAIL", "activity-saved-state-matches", f"saved={saved!r}")
    session = [l for l in lines if "UNITYQT_ACTIVITY_CURRENT" in l or ("UNITYQT_ACTIVITY_INITIALIZED" in l and '"ok":true' in l)]
    report("PASS" if session else "FAIL", "journal-activity-session", session[0].split(" ", 1)[1] if session else "no marker")
    if any("UNITYQT_ACTIVITY_INITIALIZED" in l for l in lines):
        report("INFO", "activity-limbo-found-at-startup", "the daemon had no current activity; the shell selected one")
    acts = activations(lines)
    answers = json.loads((d / "operator.json").read_text()) if (d / "operator.json").exists() else {}

    def live(name, answer_key, keys, count=1, launch_tag=None):
        answer = first_word(answers.get(answer_key, ""))
        if target != "all" and name != target:
            report("SKIP", name, "not in targeted run")
            return
        hits = [a for a in acts if any(a[2] == k or (k.endswith(":") and a[2].startswith(k)) for k in keys) and a[3]]
        if answer == "skipped" and not hits:
            report("SKIP", name, "operator skipped")
            return
        ok = len(hits) >= count
        if ok and launch_tag:
            ok = all(launched_after(lines, a[0], launch_tag) for a in hits[:count])
        report("PASS" if ok else "FAIL", f"journal-{name}", f"{len(hits)} activation(s)")
        report("PASS" if answer == "yes" else "FAIL", f"operator-{name}", answers.get(answer_key, ""))

    # Existing history: an application the activity manager has recent
    # resources for in the current activity lists them (Places takes the
    # documents group instead, as in Plasma). Counts only, no file names.
    hist = json.loads((d / "activity-history.json").read_text()) if (d / "activity-history.json").exists() else None
    if hist is None or hist.get("error") or not hist.get("database"):
        report("FAIL" if target == "recent" else "INFO", "history-database-read", str(hist and hist.get("error")))
    else:
        agents = hist.get("agents", {})
        report("INFO", "history-agents-current-activity", ", ".join(f"{a}={n}" for a, n in sorted(agents.items())) or "none")
        shown, missing, unloaded = set(), set(), 0
        for line in lines:
            m = re.search(r"UNITYQT_APPLICATION_ACTIONS (\{.*\})$", line)
            if not m:
                continue
            try:
                ev = json.loads(m.group(1))
            except json.JSONDecodeError:
                continue
            desktop = str(ev.get("desktopId", "")).rsplit("/", 1)[-1]
            agent = desktop[:-len(".desktop")] if desktop.endswith(".desktop") else desktop
            caps = ev.get("capabilities", [])
            if agents.get(agent) and "places" not in caps:
                if ev.get("activityLoaded") is False:
                    unloaded += 1
                (shown if "recent" in caps else missing).add(agent)
        report("PASS" if not unloaded else "FAIL", "history-activity-tracker-loaded", f"{unloaded} quicklist(s) before load")
        ok = bool(shown) and not missing
        report("PASS" if ok else ("FAIL" if target == "recent" or missing else "INFO"), "history-shown-as-recent-files",
               f"shown={sorted(shown)} missing={sorted(missing)}")

    live("new-instance", "newinstance", ["new-instance"], 1, "UNITYQT_APPLICATION_LAUNCH")
    live("places", "places", ["place:"], 1, "UNITYQT_APPLICATION_OPEN_URLS")
    live("recent", "recent", ["recent:"], 1, "UNITYQT_APPLICATION_OPEN_URLS")
    live("media", "media", ["media:playpause"], 2)
    live("mute", "mute", ["audio:mute"], 2)

    # Invariants over every quicklist the shell showed during the session.
    lists = list(quicklists(lines))
    dup_quit = dup_new = launcher_rows = media_many = 0
    for q in lists:
        rows = q.get("quicklist", {}).get("rows", [])
        keys = [r.get("key", "") for r in rows]
        if sum(1 for r in rows if r.get("text") == "Quit") > 1:
            dup_quit += 1
        ids = [k[len("action:"):] for k in keys if k.startswith("action:")]
        if "new-instance" in keys and any((i.lower().startswith("new") and i.lower().endswith("window")) or i == "WindowNew" for i in ids):
            dup_new += 1
        windows = [k for k in keys if k.startswith("window:")]
        if str(q.get("identity", "")).startswith("pin:") and not windows and ("new-instance" in keys or "audio:mute" in keys):
            launcher_rows += 1
        if len(windows) >= 2 and any(k.startswith("media:") and k != "media:quit" for k in keys):
            media_many += 1
    report("PASS" if lists or target != "all" else "FAIL", "journal-quicklists-recorded", f"{len(lists)} quicklist states")
    report("PASS" if not dup_quit else "FAIL", "invariant-single-quit", str(dup_quit))
    report("PASS" if not dup_new else "FAIL", "invariant-no-duplicate-new-window", str(dup_new))
    report("PASS" if not launcher_rows else "FAIL", "invariant-no-window-actions-for-launcher-items", str(launcher_rows))
    report("PASS" if not media_many else "FAIL", "invariant-no-media-for-two-windows", str(media_many))
    for key in ("redundant", "preserved", "appearance"):
        if target != "all":
            report("SKIP", f"operator-{key}", "not in targeted run")
            continue
        report("PASS" if first_word(answers.get(key, "")) == "yes" else "FAIL", f"operator-{key}", answers.get(key, ""))

    fails = results.count("FAIL")
    skips = results.count("SKIP")
    print(f"RESULT {'PASS' if not fails else 'FAIL'} {fails}" + (f" ({skips} skipped)" if skips else ""))
    return 1 if fails else 0


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] != "--physical":
        print(__doc__)
        sys.exit(2)
    sys.exit(physical(pathlib.Path(sys.argv[2])))
