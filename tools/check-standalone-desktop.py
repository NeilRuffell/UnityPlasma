#!/usr/bin/env python3
"""Strict background geometry, stacking, restart and independent capture checks."""
import hashlib,json,pathlib,struct,sys
root=pathlib.Path(sys.argv[1])
def records(phase,name,marker):
    return [json.loads(l.split(marker+" ",1)[1]) for l in
        (root/phase/name).read_text().splitlines() if marker+" " in l]
def snapshot(phase):
    r=records(phase,"kwin.log","UNITYQT_GEOMETRY")
    assert len(r)==1,r
    return r[0]
def rect(row):return tuple(row[k] for k in ("x","y","w","h"))
assert not snapshot("gap")["desktops"],snapshot("gap")
images={}
for phase in ("before","after","task-restored"):
    s=snapshot(phase)
    pid=int((root/("before" if phase=="before" else "after")/"shell-pid.txt").read_text())
    assert len(s["desktops"])==2,s
    for screen in s["screens"]:
        matches=[d for d in s["desktops"] if d["name"]==screen["name"]]
        assert len(matches)==1,matches
        d=matches[0]
        assert d["pid"]==pid and rect(d)==rect(screen),d
        assert d["behindFixture"] and d["skipTaskbar"] and not d["active"],d
    if phase=="task-restored":continue
    rows=records(phase,"shell.log","UNITYQT_DESKTOP")
    assert len(rows)==2,rows
    assert len({r["screen"] for r in rows})==2,rows
    for r in rows:
        assert (r["w"],r["h"])==(1366,768) and abs(r["dpr"]-1.5)<.01,r
        data=(root/phase/r["file"]).read_bytes()
        assert data[:8]==b"\x89PNG\r\n\x1a\n"
        assert struct.unpack(">II",data[16:24])==(2049,1152)
        images[phase,r["screen"]]=hashlib.sha256(data).hexdigest()
for _,name in list(images):
    assert images["before",name]==images["after",name],name
print("PASS: two full-output desktop backgrounds behind fixture; no active/taskbar desktop; shell-free gap and exact capture continuity")
