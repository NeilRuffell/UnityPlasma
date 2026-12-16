#!/usr/bin/env python3
"""Read-only physical monitor continuity gate. Run in the native UnityQt session."""
import json
import pathlib
import re
import subprocess
import tempfile
import time
import uuid
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
UNIT = "plasma-plasmashell.service"

def run(*args):
    return subprocess.check_output(args, text=True, timeout=15).strip()

def identity():
    pid = lambda unit: int(run("systemctl", "--user", "show", unit, "-p", "MainPID", "--value"))
    owner = run("busctl", "--user", "call", "org.freedesktop.DBus",
                "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner", "s", "org.kde.KWin")
    shell_owner = run("busctl", "--user", "call", "org.freedesktop.DBus",
                "/org/freedesktop/DBus", "org.freedesktop.DBus", "NameHasOwner", "s", "org.kde.plasmashell")
    result = dict(shell=pid(UNIT), kwin=pid("plasma-kwin_wayland.service"), owner=owner,
                  plasma_shell_owner=shell_owner)
    assert result["shell"] and result["kwin"] and shell_owner == "b false", result
    return result

def observe(directory, stage):
    marker = "UNITYQT_HOTPLUG_" + uuid.uuid4().hex
    source = (ROOT / "tests/standalone-geometry.js").read_text()
    source = source.replace('console.log("UNITYQT_GEOMETRY "+JSON.stringify({', 
        'var ordinary=Array.from(workspace.windowList()).filter(w=>w.normalWindow && w.pid>0).map(w=>({id:String(w.internalId),pid:w.pid}));\n    console.log("' + marker + ' "+JSON.stringify({ordinary:ordinary,')
    assert marker in source
    def call(*args):
        return run("gdbus", "call", "--session", "--dest", "org.kde.KWin", *args)
    with tempfile.TemporaryDirectory() as tmp:
        p = pathlib.Path(tmp) / "observe.js"
        p.write_text(source)
        response = call("--object-path", "/Scripting", "--method", "org.kde.kwin.Scripting.loadScript", str(p), marker)
        match = re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*", response)
        assert match, response
        try:
            call("--object-path", "/Scripting/Script"+match[1], "--method", "org.kde.kwin.Script.run")
            rows = None
            for _ in range(20):
                journal = run("journalctl", "--user", "-b", "-u", "plasma-kwin_wayland.service", "-n", "300", "--no-pager", "-o", "cat")
                for line in journal.splitlines():
                    if marker+" " in line:
                        rows = json.loads(line.split(marker+" ", 1)[1])
                if rows is not None:
                    break
                time.sleep(.25)
            assert rows is not None, "KWin snapshot missing"
        finally:
            call("--object-path", "/Scripting", "--method", "org.kde.kwin.Scripting.unloadScript", marker)
    rows["identity"] = identity()
    (directory / (stage+".json")).write_text(json.dumps(rows, indent=2)+"\n")
    log = run("journalctl", "--user", "-b", "-u", UNIT, "-n", "200", "--no-pager", "-o", "cat")
    (directory / (stage+".log")).write_text(log+"\n")
    return rows

def validate(rows):
    pid = rows["identity"]["shell"]
    screens = rows["screens"]
    assert screens and len(rows["docks"]) == 2*len(screens) and len(rows["desktops"]) == len(screens), rows
    rect = lambda r: tuple(r[k] for k in ("x","y","w","h"))
    # KWin's fractional logical workarea and Qt's integer screen rectangle
    # differ by rounding (e.g. 1642.666... versus 1643 at scale 1.5).
    near = lambda a,b: all(abs(v-w)<=1 for v,w in zip(a,b))
    for screen in screens:
        x,y,w,h = rect(screen)
        name = screen["name"]
        assert near(rect(screen["workarea"]), (x+64,y+24,w-64,h-24)), screen
        assert sorted(rect(d) for d in rows["docks"] if d["name"]==name and d["pid"]==pid) == sorted([(x,y,w,24),(x,y+24,64,h-24)]), rows
        assert [rect(d) for d in rows["desktops"] if d["name"]==name and d["pid"]==pid] == [(x,y,w,h)], rows
    return {s["name"] for s in screens}

def continuity(before, after):
    assert before["identity"] == after["identity"], "Shell or KWin identity changed"
    ordinary = lambda r: {(w["id"],w["pid"]) for w in r["ordinary"]}
    assert ordinary(before) and ordinary(before) <= ordinary(after), "Original ordinary windows missing"

def main(directory):
    first = observe(directory, "before")
    baseline = validate(first)
    if input("External monitor available for extended-mode testing? [y/N] ").strip().lower() not in ("y","yes"):
        (directory / "result.txt").write_text("BASELINE PASS; HOTPLUG SKIPPED: no external monitor\n")
        print("BASELINE PASS; hotplug skipped")
        return
    input("Connect an external monitor in extended mode; wait for both shell surfaces, then press Enter: ")
    time.sleep(2)
    added = observe(directory, "connected")
    assert baseline < validate(added), "Expected an additional extended output"
    continuity(first, added)
    input("Disconnect the external monitor; wait for shell surfaces, then press Enter: ")
    time.sleep(2)
    removed = observe(directory, "disconnected")
    assert validate(removed) == baseline, "Original output set not restored"
    continuity(first, removed)
    print("PASS: dock/background geometry, work areas, shell/KWin identity and ordinary windows")

if __name__ == "__main__":
    evidence = ROOT / "evidence"
    evidence.mkdir(exist_ok=True)
    directory = pathlib.Path(tempfile.mkdtemp(prefix="standalone-hotplug-", dir=evidence))
    archive = pathlib.Path.home() / ("unityplasma-"+directory.name+".zip")
    rc = 1
    try:
        main(directory)
        rc = 0
    except (Exception, KeyboardInterrupt) as exc:
        print("FAIL:", repr(exc))
        (directory / "failure.txt").write_text(repr(exc)+"\n")
    finally:
        (directory / "exit-status.txt").write_text(str(rc)+"\n")
        with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED) as z:
            for path in sorted(directory.iterdir()):
                if path.is_file():
                    z.write(path, path.name)
        print("Evidence:", archive)
    raise SystemExit(rc)
