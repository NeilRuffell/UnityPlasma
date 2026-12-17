#!/usr/bin/env python3
"""Checker for Unity launcher tooltip/quicklist popup evidence.

  --nested OUT    cloud nested KWin run (tools/cloud-verify/nested-launcher-popups.sh)
  --physical DIR  host qualification directory (qualify-standalone-launcher-popups.sh)

Compositor geometry comes from KWin's own stacking order (a KWin script),
independently of the shell's intended geometry logged as UNITYQT_LAUNCHER_TOOLTIP
and UNITYQT_QUICKLIST_OPEN. Each popup must sit exactly where Unity's
positioning places it, relative to the launcher dock KWin reports.
"""
import datetime, json, pathlib, re, sys

failures = 0
inconclusive = 0
def check(ok, name, detail=""):
    global failures
    print(("PASS " if ok else "FAIL ") + name + ("" if ok else " " + str(detail)))
    if not ok:
        failures += 1

def unresolved(name, detail):
    """Evidence that cannot decide either way (an unsynchronised legacy sample)."""
    global inconclusive
    inconclusive += 1
    print("INCONCLUSIVE " + name + " " + str(detail))

# KWin's default "Fading popups" effect keeps a closed popup in the stacking
# order as a deleted window for animationTime(150) * 4 = 600 ms
# (kwin-wayland/effects/fadingpopups/contents/code/main.js, KWin 6.7.5).
FADE_OUT = datetime.timedelta(milliseconds=600)

def affirmative(answer, extra=()):
    """'yes', 'y', 'yes perfect', 'Yes.' ... : the first word decides."""
    words = re.findall(r"[a-z/]+", answer.lower())
    return bool(words) and (words[0] in ("yes", "y") or answer.strip().lower() in extra)

def stamp(text):
    return datetime.datetime.strptime(text, "%Y-%m-%dT%H:%M:%S.%f")

def timed_events(log, tag):
    rows = []
    for line in log.splitlines():
        i = line.find(tag + " {")
        if i >= 0:
            try:
                rows.append((stamp(line.split(" ", 1)[0]), json.loads(line[i + len(tag) + 1:])))
            except ValueError:
                pass
    return rows

def dumps(log):
    out = {}
    for line in log.splitlines():
        m = re.search(r"UQPOPUP_DUMP (\S+) (\{.*\})", line)
        if m:
            out[m[1]] = json.loads(m[2])
    return out

def events(log, tag):
    rows = []
    for line in log.splitlines():
        i = line.find(tag + " {")
        if i >= 0:
            rows.append(json.loads(line[i + len(tag) + 1:]))
    return rows

def launcher(d):
    docks = [w for w in d["windows"] if w["dock"] and w["w"] == 64]
    return docks[0] if docks else None

def popups(d):
    # Closed windows can stay in the stacking order during KWin's close effect.
    return [w for w in d["windows"] if w["popup"] and not w.get("deleted")]

def same_place(popup, dock, x, y, w, h):
    # Position is exact (explicit xdg_positioner). KWin reports the size from the
    # buffer, which at a fractional scale is the logical size rounded up to whole
    # device pixels: allow less than one logical pixel.
    return (popup["x"] == dock["x"] + x and popup["y"] == dock["y"] + y
            and 0 <= popup["w"] - w < 1 and 0 <= popup["h"] - h < 1)

def nested_phase(path, name, windows):
    kwin = (path / "kwin.log").read_text(errors="replace")
    shell = (path / "shell.log").read_text(errors="replace")
    d = dumps(kwin)
    steps = ["initial", "tooltip-dash-delayed", "tooltip-alpha-immediate", "tooltip-overlap", "tooltip-left-launcher",
             "quicklist-open", "quicklist-keys", "quicklist-escape", "quicklist-window-activated"]
    check(all(s in d for s in steps), name + " all compositor dumps present", [s for s in steps if s not in d])
    if not all(s in d for s in steps):
        return
    dock = launcher(d["initial"])
    screen = d["initial"]["screen"]
    check(dock is not None, name + " launcher dock found")
    if dock is None:
        return
    check(not popups(d["initial"]), name + " no popup before hover", popups(d["initial"]))
    tips = events(shell, "UNITYQT_LAUNCHER_TOOLTIP")
    dash = [t for t in tips if t["id"] == "dash"]
    alpha = [t for t in tips if t["id"] == "app:org.unityqt.alpha"]
    check(len(dash) == 1 and dash[0]["text"] == "Dash", name + " dash tooltip after the hover delay", dash)
    p = popups(d["tooltip-dash-delayed"])
    check(len(p) == 1 and dash and same_place(p[0], dock, dash[0]["x"], dash[0]["y"], dash[0]["w"], dash[0]["h"]),
          name + " dash tooltip at Unity geometry (KWin)", (p, dash))
    # Tip x = icon centre (32) + 48/2 + 1 = 57; window x = 57 - shadow padding 8.
    check(bool(dash) and dash[0]["anchorX"] == 57 and dash[0]["x"] == 49, name + " tooltip anchor 57, window x 49 (not slid to 64)", dash)
    p = popups(d["tooltip-alpha-immediate"])
    check(len(alpha) == 1, name + " one alpha tooltip for the whole hover sequence (no oscillation)", alpha)
    check(len(p) == 1 and alpha and same_place(p[0], dock, alpha[0]["x"], alpha[0]["y"], alpha[0]["w"], alpha[0]["h"]),
          name + " alpha tooltip immediately after a shown tooltip, at Unity geometry (KWin)", (p, alpha))
    if alpha:
        check(alpha[0]["anchorY"] == 327 and alpha[0]["y"] == 327 - 21, name + " tooltip arrow centred on the icon", alpha[0])
        check(alpha[0]["text"] == "UnityQt Popup Alpha 1", name + " tooltip text is the group's name", alpha[0])
    p = popups(d["tooltip-overlap"])
    check(len(p) == 1 and alpha and same_place(p[0], dock, alpha[0]["x"], alpha[0]["y"], alpha[0]["w"], alpha[0]["h"]),
          name + " tooltip stays while the pointer is inside its window extent (input transparent)", p)
    check(not popups(d["tooltip-left-launcher"]), name + " tooltip hidden after leaving the launcher", popups(d["tooltip-left-launcher"]))
    opens = events(shell, "UNITYQT_QUICKLIST_OPEN")
    check(len(opens) == 2, name + " quicklist opened twice by right click", len(opens))
    if not opens:
        return
    q = opens[0]["quicklist"]
    p = popups(d["quicklist-open"])
    check(len(p) == 1 and same_place(p[0], dock, q["x"], q["y"], q["w"], q["h"]),
          name + " quicklist at Unity geometry beside the clicked icon (KWin)", (p, q))
    check(q["x"] == 49, name + " quicklist window x 49 (arrow overlaps the launcher like Unity)", q)
    rows = q["rows"]
    kinds = [r["kind"] for r in rows]
    want = ["label", "separator"] + ["label"] * windows + ["separator", "label"]
    active = [r for r in rows if r["key"].startswith("window:") and r["active"]]
    check(len(kinds) == len(want) and kinds[0] == "label" and rows[0]["bold"] and rows[0]["key"] == "app"
          and kinds[1] == "separator" and [r["key"].startswith("window:") for r in rows[2:2 + windows]] == [True] * windows
          and kinds[2 + windows] == "separator" and rows[-1]["key"] == "quit" and rows[-1]["text"] == "Quit"
          and len(active) <= 1 and all(r["kind"] == "radio" for r in active)
          and all(r["kind"] == "label" for r in rows[2:2 + windows] if not r["active"]),
          name + " rows: bold identity, separator, windows (active radio), separator, Quit", rows)
    tip = dock["y"] + q["y"] + 8 + 4 + q["upperSize"] + 9
    check(tip == dock["y"] + 327, name + " quicklist arrow tip on the icon centre", (tip, q))
    bottom = dock["y"] + q["y"] + q["h"]
    if name == "s15":
        check(len(active) == 1, name + " the active window carries the radio marker", rows)
    if name == "s15":
        check(q["upperSize"] > 4 and bottom == dock["y"] + dock["h"] == screen["y"] + screen["h"],
              name + " quicklist displaced to end at the output bottom, arrow moved down", (q, dock, screen))
    else:
        check(q["upperSize"] == 4 and bottom <= dock["y"] + dock["h"], name + " quicklist undisplaced away from the edge", q)
    check(len(popups(d["quicklist-keys"])) == 1, name + " quicklist stays open during keyboard navigation")
    check(not popups(d["quicklist-escape"]) and "UNITYQT_QUICKLIST_DISMISSED" in shell, name + " Escape dismisses the quicklist")
    acts = re.findall(r'UNITYQT_QUICKLIST_ACTIVATE "[^"]*" "(window:\d+)"', shell)
    final = d["quicklist-window-activated"]
    actives = [w["caption"] for w in final["windows"] if w["active"]]
    check(len(acts) == 1 and not popups(final) and actives == ["UnityQt Popup Alpha 1"],
          name + " Down, Down, Return activates the first window entry through KWin", (acts, actives))
    check("UNITYQT_ARGUMENT_OR_PLATFORM_REJECTED" not in shell and "qt.qpa.wayland: Failed to create grabbing popup" not in shell
          and "Cannot attach popup" not in shell, name + " no Qt/LayerShellQt popup errors")

def main():
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == "--nested":
        out = pathlib.Path(a[1])
        nested_phase(out / "s1", "s1", 2)
        nested_phase(out / "s15", "s15", 5)
    elif len(a) == 2 and a[0] == "--physical":
        physical(pathlib.Path(a[1]))
    else:
        print(__doc__)
        return 2
    print("RESULT", "PASS" if failures == 0 else "FAIL", failures,
          ("(%d inconclusive)" % inconclusive) if inconclusive else "")
    return 1 if failures else 0

def physical(path):
    """Host run: fixture summary, shell journal markers, KWin dumps, operator answers."""
    run = path / "run"
    summary = (path / "fixture-summary.txt").read_text() if (path / "fixture-summary.txt").exists() else ""
    check(summary.count("RESULT PASS") == 5 and "FAIL" not in summary, "host offscreen fixture at 1, 1.25, 1.5, 1.75, 2", summary)
    shell = (run / "shell.log").read_text(errors="replace") if (run / "shell.log").exists() else ""
    # steps.txt: "NAME START END" (current script) or "NAME END" (first archives,
    # where END is taken after the KWin script returned).
    steps = {}
    for line in ((run / "steps.txt").read_text() if (run / "steps.txt").exists() else "").splitlines():
        f = line.split()
        if len(f) >= 2:
            steps[f[0]] = (stamp(f[1]), stamp(f[-1]), len(f) == 3)
    def dump(name):
        p = run / ("kwin-%s.json" % name)
        return json.loads(p.read_text()) if p.exists() else None
    def placed(popup_rows, d, x, y, w, h):
        # The popup sits at the requested position relative to one of the launcher docks.
        docks = [v for v in d["windows"] if v["dock"] and v["w"] == 64]
        return any(len(popup_rows) == 1 and same_place(popup_rows[0], k, x, y, w, h) for k in docks)
    timed_tips = timed_events(shell, "UNITYQT_LAUNCHER_TOOLTIP")
    def fading(w, d, name):
        # Legacy dumps lack KWin's "deleted" flag: a popup that exactly matches a
        # tooltip the shell replaced within the fade-out time before the sample
        # is KWin's closing animation, not a live window.
        if name not in steps:
            return False
        end = steps[name][1]
        docks = [v for v in d["windows"] if v["dock"] and v["w"] == 64]
        replaced = [t for (_, t), (later, _) in zip(timed_tips, timed_tips[1:]) if end - FADE_OUT <= later <= end]
        return any(same_place(w, k, t["x"], t["y"], t["w"], t["h"]) for t in replaced for k in docks)
    def pops(d, name=""):
        if not d:
            return []
        rows = [w for w in d["windows"] if w["popup"]]
        if any("deleted" in w for w in rows):
            return [w for w in rows if not w["deleted"]]
        return [w for w in rows if not fading(w, d, name)]
    def current_tip(name):
        # The tooltip the shell had shown most recently when the sample began.
        when = steps[name][0] if name in steps else None
        shown = [t for at, t in timed_tips if when is None or at <= when]
        return shown[-1] if shown else None
    tips = events(shell, "UNITYQT_LAUNCHER_TOOLTIP")
    alpha = [t for t in tips if "org.unityqt.alpha" in t["id"]]
    d = dump("tooltip-alpha")
    check(bool(alpha) and d is not None and placed(pops(d, "tooltip-alpha"), d, alpha[0]["x"], alpha[0]["y"], alpha[0]["w"], alpha[0]["h"]),
          "physical: tooltip at Unity geometry beside the icon (KWin)", (alpha[:1], pops(d, "tooltip-alpha")))
    check(bool(alpha) and alpha[0]["x"] == alpha[0]["anchorX"] - 8 and alpha[0]["y"] == alpha[0]["anchorY"] - 21,
          "physical: tooltip arrow on the icon centre", alpha[:1])
    d = dump("tooltip-second")
    t = current_tip("tooltip-second")
    check(t is not None and "org.unityqt.alpha" not in t["id"] and d is not None
          and placed(pops(d, "tooltip-second"), d, t["x"], t["y"], t["w"], t["h"]),
          "physical: second tooltip replaces the first (KWin)", (t, pops(d, "tooltip-second")))
    gone = dump("tooltip-gone")
    left = pops(gone, "tooltip-gone")
    synchronised = steps.get("tooltip-gone", (None, None, False))[2]
    if gone is not None and left and not synchronised:
        # First archives sampled a fixed 3 s after the prompt, with no proof the
        # pointer had left; the shell logs no hide marker.
        unresolved("physical: tooltip hidden after leaving the launcher (sample not synchronised with the pointer leaving)", left)
    else:
        check(gone is not None and not left, "physical: tooltip hidden after leaving the launcher", left)
    opens = events(shell, "UNITYQT_QUICKLIST_OPEN")
    qa = [o for o in opens if "org.unityqt.alpha" in o["identity"]]
    d = dump("quicklist-alpha")
    if qa:
        q = qa[0]["quicklist"]
        check(d is not None and placed(pops(d, "quicklist-alpha"), d, q["x"], q["y"], q["w"], q["h"]), "physical: quicklist at Unity geometry beside the icon (KWin)", (q, pops(d, "quicklist-alpha")))
        rows = q["rows"]
        windows = [r for r in rows if r["key"].startswith("window:")]
        check(rows[0]["key"] == "app" and rows[0]["bold"] and len(windows) == 2 and rows[-1]["key"] == "quit"
              and sum(1 for r in windows if r["active"] and r["kind"] == "radio") <= 1,
              "physical: test quicklist rows (bold identity, two windows, Quit)", rows)
        acts = re.findall(r'UNITYQT_QUICKLIST_ACTIVATE "[^"]*alpha[^"]*" "(window:\d+)"', shell)
        wa = dump("window-activated")
        captions = {r["key"]: r["text"] for r in rows}
        active = [w["caption"] for w in wa["windows"] if w["active"]] if wa else []
        check(bool(acts) and active == [captions.get(acts[0])], "physical: keyboard selection activates that window (KWin)", (acts, active))
    else:
        check(False, "physical: test quicklist opened", opens)
    check(shell.count("UNITYQT_QUICKLIST_DISMISSED") >= 2, "physical: Escape and outside click dismiss", shell.count("UNITYQT_QUICKLIST_DISMISSED"))
    target = (run / "exporter-target.txt").read_text().strip() if (run / "exporter-target.txt").exists() else ""
    exporter = (run / "exporter.log").read_text(errors="replace") if (run / "exporter.log").exists() else ""
    if target:
        qp = [o["quicklist"]["rows"] for o in opens if target[:-len(".desktop")] in o["identity"]]
        first = qp[0] if qp else []
        texts = [r["text"] for r in first]
        check(len(qp) >= 2 and texts[:4] == ["UnityQt Test Action", "", "UnityQt Test Toggle", "UnityQt Test Disabled"]
              and "UnityQt Test Hidden" not in texts and not first[3]["enabled"] and first[2]["kind"] == "check" and not first[2]["active"],
              "physical: LauncherEntry rows first, exporter order, disabled kept, hidden dropped", first)
        check(len(qp) >= 2 and any(r["text"] == "UnityQt Test Toggle" and r["active"] for r in qp[1]),
              "physical: dynamic toggle state refreshed", qp[1:2])
        check(re.findall(r"FIXTURE_EVENT (\d+)", exporter)[:2] == ["3", "1"], "physical: exporter received the clicks", exporter)
    else:
        check(False, "physical: a pinned application for the exporter rows", target)
    after = dump("after-quit")
    left = [w for w in (after or {}).get("windows", []) if w["caption"].startswith("UnityQt LQP")]
    check(after is not None and not left, "physical: Quit closed the test windows", left)
    check("xdg_popup" not in shell and "QQuickPopup" not in shell and "positioner" not in shell, "physical: no popup errors in the shell journal")
    check((run / "shell-alive.txt").exists() and (run / "shell-alive.txt").read_text().strip() == "alive", "physical: shell not restarted")
    answers = json.loads((path / "operator.json").read_text()) if (path / "operator.json").exists() else {}
    for k, v in answers.items():
        ok = affirmative(v, ("skipped", "not applicable", "n/a") if k in ("optional", "monitors") else ())
        check(ok, "operator: " + k, v)

if __name__ == "__main__":
    sys.exit(main())
