#!/usr/bin/env python3
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
def geometry(phase):
    rows=[json.loads(line.split("UNITYQT_GEOMETRY ",1)[1])
          for line in (p/phase/"kwin.log").read_text().splitlines() if "UNITYQT_GEOMETRY " in line]
    assert len(rows)==1,rows
    return rows[0]
a,b=geometry("after"),geometry("release")
assert a["screens"]==b["screens"] and a["fixtures"]==b["fixtures"],(a,b)
assert len(b["docks"])==4,b
pid=int((p/"release/shell-pid.txt").read_text())
assert all(d["pid"]==pid for d in b["docks"]),b
assert (p/"after/kwin-owner.txt").read_text()==(p/"release/kwin-owner.txt").read_text()
assert int((p/"release/heartbeat.txt").read_text())>int((p/"after/heartbeat.txt").read_text())
assert (p/"release/plasma-owner.txt").read_text().strip()=="(false,)"
log=(p/"release/shell.log").read_text()
assert "UNITYQT_RELEASE_READY 2 nativeActions false" in log
assert "UNITYQT_TRAY_WATCHER_OWNED" in log and "UNITYQT_MENU_REGISTRAR_OWNED" in log
assert not any("TypeError" in l or "ReferenceError" in l or "WindowControls.qml:" in l for l in log.splitlines()),log
print("PASS: separate release executable, private isolated startup, original application and KWin retained, no Plasma shell or input protocol authorization")
