#!/usr/bin/env python3
"""Read-only KWin geometry snapshot for panel-drag evidence; no input or movement.
Same temporary read-only scripting pattern as live-window-snapshot.py."""
import json,pathlib,re,subprocess,sys,tempfile,time,uuid
def call(*args):
    return subprocess.check_output(["gdbus","call","--session","--dest","org.kde.KWin",*args],text=True,timeout=12)
marker="UNITYQT_DRAGSNAP_"+uuid.uuid4().hex
script="""(function(){var a=[]; for (var w of workspace.windowList()) {if(w.normalWindow && w.pid>0) {var g=w.frameGeometry; a.push({id:String(w.internalId),frame:[g.x,g.y,g.width,g.height],maximizeMode:Number(w.maximizeMode),active:w===workspace.activeWindow});}} var c=workspace.cursorPos; console.log("%s "+JSON.stringify({cursor:[c.x,c.y],windows:a}));})();"""%marker
with tempfile.TemporaryDirectory() as tmp:
    p=pathlib.Path(tmp)/"observe.js";p.write_text(script)
    result=call("--object-path","/Scripting","--method","org.kde.kwin.Scripting.loadScript",str(p),marker)
    m=re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*",result)
    if not m: raise RuntimeError("Unable to load read-only snapshot: "+result)
    try:
        call("--object-path","/Scripting/Script"+m[1],"--method","org.kde.kwin.Script.run")
        data=None
        for _ in range(20):
            journal=subprocess.check_output(["journalctl","--user","-b","-u","plasma-kwin_wayland.service","-n","300","--no-pager","-o","cat"],text=True)
            for line in journal.splitlines():
                if marker+" " in line: data=json.loads(line.split(marker+" ",1)[1])
            if data is not None: break
            time.sleep(.25)
        if data is None: raise RuntimeError("No KWin snapshot in journal")
        pathlib.Path(sys.argv[1]).write_text(json.dumps(data,indent=2)+"\n")
    finally:
        call("--object-path","/Scripting","--method","org.kde.kwin.Scripting.unloadScript",marker)
