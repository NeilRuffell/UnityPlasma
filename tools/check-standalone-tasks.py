#!/usr/bin/env python3
"""Assert live native model state, output filtering and a minimize/activate round trip."""
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
def read(n):
    return json.loads((p/"after"/f"task-{n}.json").read_text())
def state(n,active,minimized):
    r=read(n)
    assert r["action"]=="observe" and not r["dispatched"],r
    rows=r["states"]
    assert len(rows)==4,rows
    present=[s for s in rows if s["present"]]
    assert len(present)==2 and {s["kind"] for s in present}=={"panel","launcher"},rows
    assert len({s["screen"] for s in present})==1,rows
    assert all(s["active"]==active and s["minimized"]==minimized for s in present),rows
    panel=next(s for s in present if s["kind"]=="panel")
    if active:
        # The panel names the application, not the caption "UnityQt Reload
        # Fixture": the fixture has no desktop entry, so its app_id is shown.
        assert panel["title"]=="org.unityqt.reloadfixture" and panel["controls"],panel
        assert panel["controlsVisible"] and panel["controlsReady"],panel
        import struct
        data=(p/"after"/f"task-controls-{n}.png").read_bytes()
        assert data[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",data[16:24])==(2049,36)
    else: assert panel["title"]=="Ubuntu Desktop" and not panel["controls"],panel
    assert all(not s["active"] for s in rows if not s["present"]),rows
    return present[0]["screen"]
assert state(1,True,False)==state(3,False,True)==state(5,True,False)
for n,action in [(2,"minimize"),(4,"activate")]:
    r=read(n)
    assert r["action"]==action and r["dispatched"],r
def snap(path):
    rows=[json.loads(l.split("UNITYQT_GEOMETRY ",1)[1]) for l in path.read_text().splitlines() if "UNITYQT_GEOMETRY " in l]
    assert len(rows)==1,rows
    return rows[0]
before=snap(p/"after/kwin.log")
after=snap(p/"task-restored/kwin.log")
assert before==after,(before,after)
print("PASS: native active title and task model filtered per output; minimized and reactivated fixture; original maximized geometry and window ID restored")
