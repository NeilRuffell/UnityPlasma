#!/usr/bin/env python3
import json,os,pathlib,re,struct,sys
p=pathlib.Path(sys.argv[1])
log=(p/"menu-probe.log").read_text()
m=re.search(r"^UNITY_MENU_BUS (:\d+\.\d+)$",log,re.M)
assert m,log
assert "menu fixture shown; native true" in log,"Qt native menu exporter was not enabled"
pid=int((p/"after/menu-fixture-pid.txt").read_text())
def read(phase):return json.loads((p/"after"/f"menu-{phase}.json").read_text())
def leaves(rows):
    for row in rows:
        if not row["children"]:yield row["label"]
        else:yield from leaves(row["children"])
for phase,labels,leaf in (("A",["ProbeFile","ProbeEdit"],"ProbeOpen"),
                          ("B",["ProbeFile","ProbeView"],"ProbeOpenUpdated"),
                          ("C",["ProbeFile","ProbeTools"],"ProbeBuild")):
    r=read(phase)
    assert r["caption"]==f"UnityPlasma Menu Fixture {phase}" and r["pid"]==pid,r
    assert r["service"]==m.group(1) and r["path"].startswith("/MenuBar/"),r
    assert [x["label"] for x in r["menus"]]==labels and leaf in list(leaves(r["menus"])),r
    panels=r["panels"]
    assert len(panels)==2,panels
    assert sum(x["labels"]==labels and x["visible"] for x in panels)==1,panels
    assert sum(not x["labels"] and not x["visible"] for x in panels)==1,panels
    data=(p/"after"/f"menu-{phase}.png").read_bytes()
    assert data[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",data[16:24])==(2049,36)
    print(phase,labels,leaf,"PASS")
if os.environ.get("UNITYQT_MENU_SIGNAL_GATE")=="1":
    shell_log=(p/"after/shell.log").read_text()
    assert 'UNITYQT_MENU_SIGNAL_MODE 2000' in shell_log
    assert 'UNITYQT_MENU_SUBSCRIBE_FAILED' not in shell_log
    assert re.search(r'UNITYQT_MENU_SIGNAL "LayoutUpdated" '+re.escape('"'+m.group(1)+'"'),shell_log),shell_log[-8000:]
    assert 'UNITYQT_MENU_FETCH "compatibility"' in shell_log
    r=read("Bsilent")
    assert r["caption"]=="UnityPlasma Menu Fixture B" and r["pid"]==pid,r
    assert r["service"]==m.group(1) and r["path"]==read("B")["path"],r
    assert [x["label"] for x in r["menus"]]==["ProbeFile","ProbeNavigate"],r
    assert "ProbeOpenUpdated" in list(leaves(r["menus"])),r
    assert len(r["panels"])==2,r
    assert sum(x["labels"]==["ProbeFile","ProbeNavigate"] and x["visible"] for x in r["panels"])==1,r
    assert sum(not x["labels"] and not x["visible"] for x in r["panels"])==1,r
    data=(p/"after/menu-Bsilent.png").read_bytes()
    assert data[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",data[16:24])==(2049,36)
    assert "menu fixture same-title rename" in log
    print("PASS: native layout signal and compatibility refresh of same-window, same-title rename")
if os.environ.get("UNITYQT_MENU_POPUP_GATE")=="1":
    proof=read("A")["popup"]
    assert proof["disabledRejected"] and proof["dismissed"],proof
    assert proof["screen"]==next(s["screen"] for s in read("A")["panels"] if s["visible"]),proof
    rows=proof["rows"]
    assert len(rows)==3,rows
    assert rows[0]["label"]=="ProbeOpen" and rows[0]["enabled"] and not rows[0]["separator"],rows
    assert rows[1]["separator"],rows
    assert rows[2]["label"]=="ProbeDisabled" and not rows[2]["enabled"],rows
    assert all(r["height"]>0 for r in rows),rows
    assert "fixture file aboutToShow" in log and log.count("probe action invoked")==1,log
    assert "UNEXPECTED disabled callback" not in log,log
    data=(p/"after/menu-dropdown.png").read_bytes()
    assert data[:8]==b"\x89PNG\r\n\x1a\n"
    assert struct.unpack(">II",data[16:24])==(round(proof["width"]*proof["dpr"]),round(proof["height"]*proof["dpr"])),proof
    assert "UNITYQT_MENU_POPUP_CLICK" in (p/"after/shell.log").read_text()
    print("PASS: independent rendered dropdown, AboutToShow, enabled action, disabled rejection and dismissal")
assert read("A")["dispatched"] and "probe action invoked" in log,log
assert "menu fixture closed" in log
r=read("closed")
assert not r["menus"] and r["pid"]!=pid and all(not x["labels"] and not x["visible"] for x in r["panels"]),r
print("PASS: KWin-selected exporter, actual menu label model, property/structural updates, fixture callback and teardown")
