#!/usr/bin/env python3
"""Strict compositor and client surface geometry check; no Plasma APIs."""
import ast,json,pathlib,struct,sys
p=pathlib.Path(sys.argv[1])
def records(name,marker):
    return [json.loads(line.split(marker+" ",1)[1]) for line in
            (p/name).read_text(errors="replace").splitlines() if marker+" " in line]
def rect(o): return tuple(o[k] for k in ("x","y","w","h"))
assert ast.literal_eval((p/"plasma-owner.txt").read_text().strip().replace("false","False")) == (False,)
rows=records("shell.log","UNITYQT_SURFACE")
snapshots=records("kwin.log","UNITYQT_GEOMETRY")
assert len(rows)==4 and len(snapshots)==1,(rows,snapshots)
s=snapshots[0]
assert len(s["screens"])==2 and len(s["docks"])==4,s
assert len({o["name"] for o in s["screens"]})==2
pid=int((p/"shell-pid.txt").read_text())
assert all(d["pid"]==pid for d in s["docks"]),s
assert len({r["file"] for r in rows})==4
for o in s["screens"]:
    x,y,w,h=rect(o)
    assert (w,h)==(1366,768),o
    assert abs(o["scale"]-1.5)<.01,o
    assert rect(o["workarea"])==(x+64,y+24,w-64,h-24),o
    for kind,expected in (("panel",(x,y,w,24)),("launcher",(x,y+24,64,h-24))):
        docks=[d for d in s["docks"] if d["name"]==o["name"] and rect(d)==expected]
        assert len(docks)==1,(kind,expected,s)
        r=[r for r in rows if r["screen"]==o["name"] and r["kind"]==kind]
        assert len(r)==1,r
        r=r[0]
        assert (r["sx"],r["sy"],r["sw"],r["sh"])==(x,y,w,h),r
        assert (r["w"],r["h"])==expected[2:],r
        assert abs(r["dpr"]-o["scale"])<.01,r
        data=(p/r["file"]).read_bytes()
        assert data[:8]==b"\x89PNG\r\n\x1a\n"
        dims=struct.unpack(">II",data[16:24])
        assert dims==tuple(round(v*o["scale"]) for v in expected[2:]),(r,dims)
        print(o["name"],kind,expected,"physical",dims,"PASS")
    print(o["name"],"reserved workarea",rect(o["workarea"]),"PASS")
print("PASS: four standalone docks owned by probe PID; no Plasma shell D-Bus owner")
