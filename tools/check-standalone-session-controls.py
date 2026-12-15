#!/usr/bin/env python3
import json,pathlib,struct,sys
p=pathlib.Path(sys.argv[1])
r=json.loads((p/"after/session-controls.json").read_text())
assert r["class"]=="QMenu" and r["style"]==r["applicationStyle"] and r["paletteMatches"] and r["exposed"],r
assert r["ids"]==["lock","switch","logout","suspend","restart","shutdown"],r
assert r["enabled"]==[True,False,True,True,True,True],r
assert r["dispatched"]==["lock","logout","suspend","restart","shutdown"] and r["invalidRejected"] and r["disabledRejected"],r
data=(p/"after/session-controls.png").read_bytes()
assert data[:8]==b"\x89PNG\r\n\x1a\n"
w,h=struct.unpack(">II",data[16:24])
assert abs(w-r["width"]*r["dpr"])<=1 and abs(h-r["height"]*r["dpr"])<=1,r
for row in r["rows"]:
    assert row["w"]>0 and row["h"]>0 and row["x"]>=0 and row["y"]>=0,row
    assert row["x"]+row["w"]<=r["width"] and row["y"]+row["h"]<=r["height"],row
log=(p/"after/shell.log").read_text()
assert log.count("UNITYQT_SESSION_INTERCEPTED")==5,log[-5000:]
for phase in ("before","after"):
    log=(p/phase/"shell.log").read_text()
    assert not any("WindowControls.qml:" in line and ("unavailable" in line or "No such file" in line or "Error" in line) for line in log.splitlines()),"Missing window artwork"
print("PASS: native session menu, five intercepted actions, disabled/invalid rejection; no actual power dispatch")
