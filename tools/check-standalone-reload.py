#!/usr/bin/env python3
"""Check process/window continuity and actual maximized geometry across a shell-free gap."""
import json,pathlib,sys
root=pathlib.Path(sys.argv[1])
phases=("before","gap","after")
def read(phase,name): return (root/phase/name).read_text().strip()
def snapshot(phase):
    rows=[json.loads(line.split("UNITYQT_GEOMETRY ",1)[1])
          for line in read(phase,"kwin.log").splitlines() if "UNITYQT_GEOMETRY " in line]
    assert len(rows)==1,(phase,rows)
    return rows[0]
def rect(row): return tuple(row[k] for k in ("x","y","w","h"))
snap={p:snapshot(p) for p in phases}
assert len({read(p,"kwin-owner.txt") for p in phases})==1
assert all(read(p,"plasma-owner.txt")=="(false,)" for p in phases)
assert int(read("before","shell-pid.txt"))!=int(read("after","shell-pid.txt"))
assert not snap["gap"]["docks"],snap["gap"]
fixture_pid=int((root/"fixture-pid.txt").read_text())
windows={}
for p in phases:
    s=snap[p]
    assert len(s["screens"])==2,s
    assert len(s["fixtures"])==1,(p,s)
    w=s["fixtures"][0]
    assert w["pid"]==fixture_pid and w["normal"] is True,w
    assert w["id"] and w["id"] not in ("undefined","null","{00000000-0000-0000-0000-000000000000}"),w
    assert w["maximizeMode"]==3,w
    screen=[o for o in s["screens"] if o["name"]==w["name"]]
    assert len(screen)==1,(p,w)
    if p=="gap":
        for o in s["screens"]: assert rect(o["workarea"])==rect(o),o
    # During the gap a maximized window may resize; require its actual final
    # geometry before and after to equal KWin's reserved work area.
    else:
        assert rect(w)==rect(screen[0]["workarea"]),(p,w,screen[0])
    windows[p]=w
    print(p,"fixture",w,"workarea",screen[0]["workarea"])
assert windows["before"]==windows["after"],windows
assert all(w["id"]==windows["before"]["id"] and w["name"]==windows["before"]["name"] for w in windows.values())
ticks=[int(read(p,"heartbeat.txt")) for p in phases]
assert ticks[0]<ticks[1]<ticks[2],ticks
print("PASS: shell PID replaced; KWin owner, application PID, window ID and output unchanged; maximized geometry restored; app event loop advanced",ticks)
