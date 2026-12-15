#!/usr/bin/env python3
import json,pathlib,re,struct,sys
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
assert read("A")["dispatched"] and "probe action invoked" in log,log
assert "menu fixture closed" in log
r=read("closed")
assert not r["menus"] and r["pid"]!=pid and all(not x["labels"] and not x["visible"] for x in r["panels"]),r
print("PASS: KWin-selected exporter, actual menu label model, property/structural updates, fixture callback and teardown")
