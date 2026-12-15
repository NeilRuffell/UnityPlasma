#!/usr/bin/env python3
"""Independent nested KWin geometry, fractional DPR and task assertions."""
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
snapshots=rows(p/"kwin.log","UNITY_KWIN_GEOMETRY")
def key(s): return (s["x"],s["y"])
def fk(f): return (f["sx"],f["sy"])
def rect(s): return tuple(s[k] for k in ("x","y","w","h"))
def near(a,b,tol=1): return len(a)==len(b) and all(abs(x-y)<=tol for x,y in zip(a,b))
assert len(screens)==2 and len({key(s) for s in screens})==2, "Expected two distinct native QScreens"
assert snapshots, "Missing compositor geometry snapshot"
snapshot=snapshots[-1]
kscreens=snapshot["screens"]
docks=snapshot["docks"]
assert len(kscreens)==2, snapshot
assert len(docks)==4, ("Expected four native dock windows",docks)
assert active, "Fixture never active"
target=key(active[-1])
assert all(key(s)==target for s in active), "Fixture moved between outputs during test"
assert all(abs(s["windowDpr"]-active[-1]["windowDpr"])<.01 for s in active), "Fixture DPR changed"
for s in screens:
    k=key(s)
    matches=[o for o in kscreens if key(o)==k and o["name"]==s["name"]]
    assert len(matches)==1, (s,kscreens)
    ks=matches[0]
    assert near(rect(ks),rect(s)), (ks,s)
    # Qt's screen DPR may be the integer buffer scale, not the fractional
    # effective window scale. Require independently measured window DPR.
    scale=ks["scale"]
    assert isinstance(scale,(int,float)) and scale>0, ks
    if k==target:
        assert abs(active[-1]["windowDpr"]-scale)<.01, ("Window and compositor scales differ",active[-1],ks)
    print("Output",s["name"],"QScreen DPR",s["dpr"],"compositor scale",scale,
          "fixture QWindow DPR",active[-1]["windowDpr"] if k==target else "not measured",flush=True)
    for kind in ("panel","launcher"):
        group=[f for f in frames if fk(f)==k and f["kind"]==kind]
        idle=[f for f in group if not f["present"]]
        assert idle, (k,kind,"missing idle capture")
        expected=(s["x"],s["y"],s["w"],24) if kind=="panel" else (s["x"],s["y"]+24,64,s["h"]-24)
        actual_docks=[d for d in docks if d["name"]==s["name"] and near(rect(d),expected)]
        assert len(actual_docks)==1, (kind,k,"compositor dock geometry",expected,docks)
        for f in group:
            assert (f["sw"],f["sh"])==(s["w"],s["h"]), f
            assert near((f["w"],f["h"]),expected[2:]), f
            data=(p/f["file"]).read_bytes()
            assert data[:8]==b"\x89PNG\r\n\x1a\n"
            dims=struct.unpack(">II",data[16:24])
            assert near(dims,(f["w"]*scale,f["h"]*scale)), (f,dims,scale)
            print("  ",kind,f["file"],"pixels",dims,"client position",(f["x"],f["y"]),
                  "compositor position",rect(actual_docks[0])[:2],flush=True)
        if k==target:
            assert any(f["present"] and f["active"] for f in group), (kind,k,"active fixture missing")
        else:
            assert not any(f["present"] or f["active"] for f in group), (kind,k,"foreign fixture visible")
        print(kind,k,"compositor geometry, capture dimensions and fixture filtering PASS",flush=True)
    print("QScreen available geometry (diagnostic)",s["ax"],s["ay"],s["aw"],s["ah"],flush=True)
print("Two native outputs qualified; fixture screen",target)
