#!/usr/bin/env python3
"""Evaluate physical panel-drag evidence from compositor-owned values.

Inputs are KWin journal lines written by the KWin plugin (pointer, frame and
restore geometry read inside KWin), the shell's journal lines, an independent
read-only KWin scripting snapshot and the operator's answers. The arithmetic
here is independent of the shell code under test.
"""
import json,pathlib,re,sys

TOL=24  # px: KWin border snapping/titlebar confinement may shift the final position

def entries(path,tag):
    out=[]
    for line in pathlib.Path(path).read_text().splitlines():
        m=re.search(tag+r"\s+(?:([a-z-]+)\s+)?(\{.*\})\s*$",line)
        if m: out.append((m.group(1),json.loads(m.group(2))))
    return out

def main(d):
    d=pathlib.Path(d)
    report=[];fail=[]
    def check(ok,name,detail=""):
        report.append(("PASS" if ok else "FAIL")+" "+name+(" "+detail if detail else ""))
        if not ok: fail.append(name)
    shell=(d/"shell.log").read_text()
    before=(d/"shell-before.log").read_text() if (d/"shell-before.log").exists() else ""
    check("UNITYQT_PANEL_DRAG_AVAILABLE" in before+shell,"shell-plugin-available")
    begins=[(r,j) for r,j in entries(d/"kwin.log","UNITYQT_KWIN_DRAG_BEGIN")]
    ends=[j for _,j in entries(d/"kwin.log","UNITYQT_KWIN_DRAG_END")]
    started=[j for r,j in begins if r=="started"]
    report.append("INFO begin results: "+", ".join(r or "?" for r,_ in begins))
    shell_started=len(re.findall(r"UNITYQT_PANEL_DRAG_RESULT \d+ \"?started",shell))
    check(shell_started==len(started),"shell-and-kwin-agree",f"shell {shell_started} kwin {len(started)}")
    completed=cancelled=0
    pairs=[]
    for b in started:
        e=next((x for x in ends if x.get("window")==b.get("window") and x not in [p[1] for p in pairs]),None)
        pairs.append((b,e))
    for i,(b,e) in enumerate(pairs,1):
        p0=b["pointer"];pa=b["pointerAfter"];f0=b["frame"];rs=b["restore"]
        check(abs(p0[0]-pa[0])<0.5 and abs(p0[1]-pa[1])<0.5,f"g{i}-no-pointer-warp-at-start",f"{p0}->{pa}")
        if e is None:
            check(False,f"g{i}-move-finished");continue
        if e["maximized"]:
            cancelled+=1
            report.append(f"INFO g{i} ended maximized (cancelled, e.g. Escape); frame {e['frame']}")
            check(abs(e["frame"][2]-f0[2])<=1 and abs(e["frame"][3]-f0[3])<=1,f"g{i}-cancel-restores-maximized")
            continue
        completed+=1
        fe=e["frame"];pe=e["pointer"]
        check(abs(fe[2]-rs[2])<=1 and abs(fe[3]-rs[3])<=1,f"g{i}-restored-size",f"end {fe[2]}x{fe[3]} restore {rs[2]}x{rs[3]}")
        rx=(p0[0]-f0[0])/f0[2];ry=(p0[1]-f0[1])/f0[3]
        ex=pe[0]-rx*fe[2];ey=pe[1]-ry*fe[3]
        dx=fe[0]-ex;dy=fe[1]-ey
        warp_dx=fe[0]-(pe[0]-0.5*fe[2])
        check(abs(dx)<=TOL and abs(dy)<=TOL,f"g{i}-pointer-anchored",
              f"ratio ({rx:.3f},{ry:.3f}) delta ({dx:.1f},{dy:.1f}); centre-warp model delta x {warp_dx:.1f}")
    check(completed>=2,"two-completed-gestures",str(completed))
    check(cancelled>=1,"escape-cancel-exercised",str(cancelled))
    snap=json.loads((d/"snapshot.json").read_text())
    last=next((e for b,e in reversed(pairs) if e and not e["maximized"]),None)
    if last:
        w=next((x for x in snap["windows"] if x["id"]==last["window"]),None)
        check(w is not None,"snapshot-window-present")
        if w: report.append(f"INFO snapshot frame {w['frame']} maximizeMode {w['maximizeMode']} cursor {snap['cursor']}")
    answers=json.loads((d/"operator.json").read_text())
    for k,v in answers.items():
        check(v.strip().lower()=="yes","operator-"+k,"" if v.strip().lower()=="yes" else repr(v))
    report.append("RESULT "+("FAIL "+",".join(fail) if fail else "PASS"))
    (d/"result.txt").write_text("\n".join(report)+"\n")
    print("\n".join(report))
    return 1 if fail else 0

if __name__=="__main__":
    sys.exit(main(sys.argv[1]))
