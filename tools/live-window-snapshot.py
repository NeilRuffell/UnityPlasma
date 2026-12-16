#!/usr/bin/env python3
"""Read-only KWin window identity snapshot; no input, title, or window movement."""
import json,pathlib,re,subprocess,sys,tempfile,time,uuid
def call(*args):
    return subprocess.check_output(["gdbus","call","--session","--dest","org.kde.KWin",*args],text=True,timeout=12)
marker="UNITYQT_LIVE_"+uuid.uuid4().hex
script="""(function(){var a=[]; for (var w of workspace.windowList()) {if(w.normalWindow && w.pid>0) a.push({id:String(w.internalId),pid:w.pid});} console.log("%s "+JSON.stringify(a));})();"""%marker
with tempfile.TemporaryDirectory() as tmp:
    p=pathlib.Path(tmp)/"observe.js";p.write_text(script)
    result=call("--object-path","/Scripting","--method","org.kde.kwin.Scripting.loadScript",str(p),marker)
    m=re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*",result)
    if not m: raise RuntimeError("Unable to load read-only snapshot: "+result)
    try:
        call("--object-path","/Scripting/Script"+m[1],"--method","org.kde.kwin.Script.run")
        rows=None
        for _ in range(20):
            journal=subprocess.check_output(["journalctl","--user","-b","-u","plasma-kwin_wayland.service","-n","300","--no-pager","-o","cat"],text=True)
            for line in journal.splitlines():
                if marker+" " in line: rows=json.loads(line.split(marker+" ",1)[1])
            if rows is not None: break
            time.sleep(.25)
        if rows is None: raise RuntimeError("No KWin snapshot in journal; no update")
        if not rows: raise RuntimeError("No ordinary windows to qualify continuity")
        pathlib.Path(sys.argv[1]).write_text(json.dumps(rows,indent=2)+"\n")
    finally:
        call("--object-path","/Scripting","--method","org.kde.kwin.Scripting.unloadScript",marker)
