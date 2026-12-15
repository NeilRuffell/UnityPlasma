#!/usr/bin/env python3
"""Independent two-output assertions; no host display modification."""
import json,pathlib,struct,sys
p=pathlib.Path(sys.argv[1])
def rows(path,marker):
    result=[]
    for line in path.read_text(errors="replace").splitlines():
        if marker+" " in line:
            result.append(json.loads(line.split(marker+" ",1)[1]))
    return result
screens=rows(p/"output-probe.log","SCREEN")
active=rows(p/"output-probe.log","ACTIVE")
frames=rows(p/"plasmashell.log","UNITY_OUTPUT_FRAME")
def key(s): return (s["x"],s["y"])
def fk(f): return (f["sx"],f["sy"])
assert len(screens)==2 and len({key(s) for s in screens})==2, "Expected two distinct native QScreens"
assert active, "Fixture never active"
target=key(active[-1])
assert all(key(s)==target for s in active), "Fixture moved between outputs during test"
for s in screens:
    k=key(s)
    for kind in ("panel","launcher"):
        group=[f for f in frames if fk(f)==k and f["kind"]==kind]
        idle=[f for f in group if not f["present"]]
        assert idle, (k,kind,"missing idle capture")
        for f in group:
            assert (f["sw"],f["sh"])==(s["w"],s["h"]), f
            assert abs(f["dpr"]-s["dpr"])<.01, f
            expected=(s["x"],s["y"],s["w"],24) if kind=="panel" else (s["x"],s["y"]+24,64,s["h"]-24)
            actual=tuple(f[x] for x in ("x","y","w","h"))
            assert all(abs(a-b)<=1 for a,b in zip(actual,expected)), (kind,k,actual,expected)
            data=(p/f["file"]).read_bytes()
            assert data[:8]==b"\x89PNG\r\n\x1a\n"
            dims=struct.unpack(">II",data[16:24])
            assert all(abs(a-b)<=1 for a,b in zip(dims,(f["w"]*s["dpr"],f["h"]*s["dpr"]))), (f,dims)
        if k==target:
            assert any(f["present"] and f["active"] for f in group), (kind,k,"active fixture missing")
        else:
            assert not any(f["present"] or f["active"] for f in group), (kind,k,"foreign fixture visible")
        print(kind,k,"geometry and screen-specific fixture PASS",flush=True)
    print("QScreen available geometry (diagnostic)",s["ax"],s["ay"],s["aw"],s["ah"],flush=True)
print("Two native outputs qualified; fixture screen",target)
