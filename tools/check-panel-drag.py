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

def main(d,nested=False):
    d=pathlib.Path(d)
    root=d
    if nested: d=root/"unityqt"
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
            # KWin ends a move maximized on Escape (cancel) and also when the
            # window is dragged to the top edge (electric-border maximize). Both
            # restore the same frame and restore geometry, so the plugin
            # evidence cannot tell them apart; the operator answers do.
            cancelled+=1
            report.append(f"INFO g{i} ended maximized (Escape cancel or top-edge re-maximize; indistinguishable in KWin evidence); frame {e['frame']}")
            check(e.get("settled",True) and abs(e["frame"][2]-f0[2])<=1 and abs(e["frame"][3]-f0[3])<=1,f"g{i}-cancel-restores-maximized",f"settled {e.get('settled')}")
            continue
        completed+=1
        fe=e["frame"];pe=e["pointer"]
        if rs[2]>0 and rs[3]>0:
            check(abs(fe[2]-rs[2])<=1 and abs(fe[3]-rs[3])<=1,f"g{i}-restored-size",f"end {fe[2]}x{fe[3]} restore {rs[2]}x{rs[3]}")
        else:
            # A window first mapped maximized has no restore geometry; KWin then
            # restores to the client's own preferred size.
            report.append(f"INFO g{i} no restore geometry (mapped maximized); restored to {fe[2]}x{fe[3]}")
            check(fe[2]<f0[2] and fe[3]<f0[3],f"g{i}-left-maximized-size",f"end {fe[2]}x{fe[3]}")
        rx=(p0[0]-f0[0])/f0[2];ry=(p0[1]-f0[1])/f0[3]
        ex=pe[0]-rx*fe[2];ey=pe[1]-ry*fe[3]
        dx=fe[0]-ex;dy=fe[1]-ey
        warp_dx=fe[0]-(pe[0]-0.5*fe[2])
        check(abs(dx)<=TOL and abs(dy)<=TOL,f"g{i}-pointer-anchored",
              f"ratio ({rx:.3f},{ry:.3f}) delta ({dx:.1f},{dy:.1f}); centre-warp model delta x {warp_dx:.1f}")
    # Every started gesture is checked for no warp; the restore-size and anchor
    # arithmetic needs a gesture that ends restored. At least one must, at
    # least one must end maximized (the Escape step), and the operator's three
    # drag steps must all have reached KWin.
    check(len(pairs)>=3,"three-gestures-started",str(len(pairs)))
    check(completed>=1,"restored-gesture-arithmetic",str(completed))
    check(cancelled>=1,"maximized-ending-exercised",str(cancelled))
    snap=json.loads((d/"snapshot.json").read_text())
    last=next((e for b,e in reversed(pairs) if e and not e["maximized"]),None)
    if last:
        w=next((x for x in snap["windows"] if x["id"]==last["window"]),None)
        check(w is not None,"snapshot-window-present")
        if w: report.append(f"INFO snapshot frame {w['frame']} maximizeMode {w['maximizeMode']} cursor {snap['cursor']}")
    if nested:
        nested_checks(root,d,begins,check,report)
    else:
        answers=json.loads((d/"operator.json").read_text())
        for k,v in answers.items():
            check(v.strip().lower()=="yes","operator-"+k,"" if v.strip().lower()=="yes" else repr(v))
    report.append("RESULT "+("FAIL "+",".join(fail) if fail else "PASS"))
    (root/"result.txt").write_text("\n".join(report)+"\n")
    print("\n".join(report))
    return 1 if fail else 0

def nested_checks(root,d,begins,check,report):
    """Automated nested KWin evidence: no operator, plus exclusivity and refusals."""
    report.append("INFO nested automated run: operator questions not applicable")
    plug=(d/"plugins.txt").read_text()
    check('"unityqt-window-drag"' in plug.split("== AvailablePlugins")[0],"unityqt-session-plugin-loaded")
    check("uint32 1" in plug,"unityqt-session-version-1")
    check("UNITYQT_SMOKE_SHELL_NAME true" in (d/"shell.log").read_text(),"smoke-shell-owns-bus-name")
    before=int((d/"requests-before-negatives.txt").read_text().strip() or 0)
    after=int((d/"requests-after-negatives.txt").read_text().strip() or 0)
    check(after==before,"indicator-area-no-request",f"{before}->{after}")
    check('"caller-not-shell"' in (d/"n2-direct-caller.txt").read_text(),"direct-caller-refused",(d/"n2-direct-caller.txt").read_text().split("\n")[-2].strip())
    n3=(d/"n3-no-button.txt").read_text()
    check(any(f'"{r}"' in n3 for r in ("no-dock-grab","caller-not-shell","button-released")),"no-button-refused",n3.split("\n")[-2].strip())
    check(len([r for r,_ in begins if r=="started"])==3,"exactly-three-started")
    g=root/"gate-off"
    gk=(g/"kwin.log").read_text(); gp=(g/"plugins.txt").read_text()
    check("UNITYQT_KWIN_DRAG_PLUGIN not-unityqt-session" in gk,"gate-off-factory-declined")
    check('"unityqt-window-drag"' not in gp.split("== AvailablePlugins")[0],"gate-off-not-loaded")
    check("UNITYQT_PANEL_DRAG_UNAVAILABLE" in (g/"shell.log").read_text(),"gate-off-shell-disables-drag")
    st=(root/"stock/plugins.txt").read_text()
    check("unityqt-window-drag" not in st,"stock-kwin-does-not-discover-plugin")
    check("UNITYQT_KWIN_DRAG" not in (root/"stock/kwin.log").read_text(),"stock-kwin-no-plugin-log")

if __name__=="__main__":
    args=sys.argv[1:]
    nested=args[:1]==["--nested"]
    sys.exit(main(args[-1],nested))
