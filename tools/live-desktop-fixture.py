#!/usr/bin/env python3
"""KWin scripting helper for launcher virtual-desktop qualification.

Same temporary scripting pattern as live-window-snapshot.py. Only windows whose
caption starts with "UnityQt LDT " (the qualification's own desktop-fixture
windows) are ever changed; other windows are only read.

  state OUT.json                  desktops (ids in order), current id, fixture windows
  place CAPTION SPEC              SPEC: comma-separated desktop indexes, or "all"
  alloff CAPTION                  clear on-all-desktops (KWin puts it on the current desktop)
  popups OUT.json                 read-only: outputs, docks, popups and the active window
                                  (launcher popup qualification)
"""
import json, os, pathlib, re, subprocess, sys, tempfile, time, uuid

PREFIX = "UnityQt LDT "
NESTED_LOG = os.environ.get("UNITYQT_LDT_NESTED_KWIN_LOG", "")

def call(*args):
    return subprocess.check_output(["gdbus", "call", "--session", "--dest", "org.kde.KWin", *args], text=True, timeout=12)

def run(body):
    marker = "UNITYQT_LDT_" + uuid.uuid4().hex
    script = 'function OUT(x){console.log("%s "+JSON.stringify(x));}\n(function(){%s})();\n' % (marker, body)
    with tempfile.TemporaryDirectory() as tmp:
        p = pathlib.Path(tmp) / "ldt.js"
        p.write_text(script)
        result = call("--object-path", "/Scripting", "--method", "org.kde.kwin.Scripting.loadScript", str(p), marker)
        m = re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*", result)
        if not m:
            raise RuntimeError("Unable to load script: " + result)
        try:
            call("--object-path", "/Scripting/Script" + m[1], "--method", "org.kde.kwin.Script.run")
            for _ in range(20):
                if NESTED_LOG:  # cloud nested harness: KWin's stderr file instead of the journal
                    journal = pathlib.Path(NESTED_LOG).read_text(errors="replace")
                else:
                    journal = subprocess.check_output(["journalctl", "--user", "-b", "-u", "plasma-kwin_wayland.service",
                                                       "-n", "300", "--no-pager", "-o", "cat"], text=True)
                for line in journal.splitlines():
                    if marker + " " in line:
                        return json.loads(line.split(marker + " ", 1)[1])
                time.sleep(.25)
            raise RuntimeError("No KWin script output in journal")
        finally:
            call("--object-path", "/Scripting", "--method", "org.kde.kwin.Scripting.unloadScript", marker)

def find(caption):
    if not caption.startswith(PREFIX) or not re.fullmatch(r"[A-Za-z0-9 ]+", caption):
        raise SystemExit("refusing caption " + caption)
    return "var t=null; for (var w of workspace.windowList()) if (w.caption===%s) t=w; if (!t) {OUT({ok:false}); return;}" % json.dumps(caption)

def main():
    a = sys.argv[1:]
    if a[:1] == ["state"] and len(a) == 2:
        data = run("var ws=[]; for (var w of workspace.windowList()) if (w.caption.indexOf(%s)===0)"
                   " ws.push({caption:w.caption,all:w.onAllDesktops,desktops:w.desktops.map(function(x){return x.id;})});"
                   " OUT({desktops:workspace.desktops.map(function(x){return x.id;}),current:workspace.currentDesktop.id,windows:ws});"
                   % json.dumps(PREFIX))
        pathlib.Path(a[1]).write_text(json.dumps(data, indent=2) + "\n")
    elif a[:1] == ["place"] and len(a) == 3:
        spec = a[2]
        if spec == "all":
            body = "t.onAllDesktops=true;"
        elif re.fullmatch(r"\d+(,\d+)*", spec):
            body = "var ds=[]; for (var i of %s) { if (!workspace.desktops[i]) {OUT({ok:false}); return;} ds.push(workspace.desktops[i]); } t.desktops=ds;" % json.dumps([int(x) for x in spec.split(",")])
        else:
            raise SystemExit("bad spec")
        print(json.dumps(run(find(a[1]) + body + " OUT({ok:true,caption:t.caption,all:t.onAllDesktops,desktops:t.desktops.map(function(x){return x.id;})});")))
    elif a[:1] == ["alloff"] and len(a) == 2:
        print(json.dumps(run(find(a[1]) + " t.onAllDesktops=false; OUT({ok:true,caption:t.caption,desktops:t.desktops.map(function(x){return x.id;})});")))
    elif a[:1] == ["popups"] and len(a) == 2:
        data = run("var o=[]; for (var w of workspace.stackingOrder) if (w.dock||w.popupWindow||w.active)"
                   " o.push({caption:w.caption,popup:w.popupWindow,dock:w.dock,active:w.active,deleted:!!w.deleted,x:w.x,y:w.y,w:w.width,h:w.height,"
                   "output:w.output?w.output.name:''});"
                   " OUT({screens:workspace.screens.map(function(s){return {name:s.name,x:s.geometry.x,y:s.geometry.y,"
                   "w:s.geometry.width,h:s.geometry.height,scale:s.devicePixelRatio};}),windows:o});")
        pathlib.Path(a[1]).write_text(json.dumps(data, indent=2) + "\n")
    else:
        print(__doc__); return 2
    return 0

if __name__ == "__main__":
    sys.exit(main())
