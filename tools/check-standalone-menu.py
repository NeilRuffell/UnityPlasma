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
if os.environ.get("UNITYQT_NATIVE_MENU_GATE")=="1":
    def native(proof,name):
        assert proof["class"]=="QMenu" and proof["style"] and proof["style"]==proof["applicationStyle"],proof
        assert proof["paletteMatches"] and proof["exposed"],proof
        assert proof["width"]>0 and proof["height"]>0 and abs(proof["dpr"]-1.5)<.01,proof
        bottom=0
        for row in proof["rows"]:
            assert row["w"]>0 and row["h"]>0 and row["x"]>=0 and row["y"]>=bottom,row
            assert row["x"]+row["w"]<=proof["width"] and row["y"]+row["h"]<=proof["height"],row
            bottom=row["y"]+row["h"]
        data=(p/"after"/(name+".png")).read_bytes()
        assert data[:8]==b"\x89PNG\r\n\x1a\n"
        w,h=struct.unpack(">II",data[16:24])
        assert abs(w-proof["width"]*proof["dpr"])<=1 and abs(h-proof["height"]*proof["dpr"])<=1,proof
        return data
    a=read("A")["popup"]
    native(a,"menu-dropdown")
    assert a["disabledRejected"] and a["dismissed"],a
    assert a["screen"]==next(s["screen"] for s in read("A")["panels"] if s["visible"]),a
    rows=a["rows"]
    assert len(rows)==3 and rows[0]["label"]=="ProbeOpen" and rows[0]["enabled"] and rows[1]["separator"],rows
    assert rows[2]["label"]=="ProbeDisabled" and not rows[2]["enabled"],rows
    cascade=read("Bsilent")["cascade"]
    native(cascade,"menu-cascade")
    native(cascade["parent"],"menu-cascade-parent")
    native(cascade["deep"],"menu-deep")
    assert cascade["disabledRejected"] and cascade["wrongParentRejected"] and cascade["keyboardDispatched"] and cascade["dismissed"],cascade
    assert [r["label"] for r in cascade["rows"]]==["ProbeNested","ProbeNestedDisabled","ProbeDeeper"],cascade
    assert cascade["rows"][2]["submenu"] and not cascade["rows"][1]["enabled"],cascade
    assert [r["label"] for r in cascade["deep"]["rows"]]==["ProbeDeepAction"],cascade
    assert log.count("fixture deep invoked")==1 and "fixture deep aboutToShow" in log and "fixture nested aboutToShow" in log,log
    assert "UNEXPECTED" not in log,log
    interaction=read("C")["interaction"]
    assert all(interaction[k] for k in ("escapeDismissed","outsideDismissed","reopened")),interaction
    checked,unchecked=interaction["checked"],interaction["unchecked"]
    assert native(checked,"menu-checked")!=native(unchecked,"menu-unchecked")
    for proof,state in ((checked,True),(unchecked,False)):
        rows=proof["rows"]
        assert [r["label"] for r in rows]==["ProbeBuild","ProbeToggle"],rows
        assert rows[1]["checkable"] and rows[1]["checked"] is state,rows
    assert log.count("fixture toggle triggered false")==1 and log.count("probe action invoked")==1,log
    assert "fixture file aboutToShow" in log
    assert read("closed")["popupsHidden"] and read("closed")["staleNestedRejected"]
    shell_log=(p/"after/shell.log").read_text()
    assert "UNITYQT_NESTED_INPUT_BOUND" in shell_log and shell_log.count("UNITYQT_NATIVE_MENU_CLICK")==3,shell_log[-6000:]
    print("PASS: native QMenu/QStyle, geometry, check state, recursive submenus, nested compositor pointer/keyboard, dismissal, guarded dispatch")
assert read("A")["dispatched"] and "probe action invoked" in log,log
assert "menu fixture closed" in log
r=read("closed")
assert not r["menus"] and r["pid"]!=pid and all(not x["labels"] and not x["visible"] for x in r["panels"]),r
print("PASS: KWin-selected exporter, actual menu label model, property/structural updates, fixture callback and teardown")
