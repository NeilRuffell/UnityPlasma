#!/usr/bin/env python3
import json,os,pathlib,re,struct,sys
p=pathlib.Path(sys.argv[1])
pid=int((p/"after/tray-fixture-pid.txt").read_text())
shell=int((p/"after/shell-pid.txt").read_text())
owner=re.fullmatch(r"\s*\((?:uint32\s+)?(\d+),\)\s*", (p/"tray-watcher-pid.txt").read_text())
assert owner and int(owner.group(1))==shell,owner
def read(phase):return json.loads((p/"after"/f"tray-{phase}.json").read_text())
shell_log=(p/"after/shell.log").read_text()
assert "UNITYQT_TRAY_REGISTER_AUTHORIZED" in shell_log,shell_log[-4000:]
assert not any("StandalonePanel.qml:" in line and "TypeError" in line for line in shell_log.splitlines()),"Panel binding error"
r=read("registered")
action_gate=os.environ.get("UNITYQT_TRAY_ACTION_GATE")=="1"
if action_gate: assert r.get("activationRequested") is True,r
assert len(r["registered"])==1 and len(r["panels"])==2,r
primary=[s for s in r["panels"] if s["primary"]]
assert len(primary)==1,primary
s=primary[0]
assert s["visible"] and len(s["rows"])==1,s
item=s["rows"][0]
assert item["pid"]==pid and item["key"]==r["registered"][0],item
assert item["status"]=="Active" and item["ready"] and item["pixmap"] and item["w"]>0 and item["h"]>0,item
assert all(not s["visible"] and not s["rows"] for s in r["panels"] if not s["primary"]),r
data=(p/"after/tray-registered.png").read_bytes()
assert data[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",data[16:24])==(2049,36)
if os.environ.get("UNITYQT_TRAY_SIGNAL_GATE")=="1":
    assert "UNITYQT_TRAY_SIGNAL_MODE" in shell_log
    assert re.search(r'UNITYQT_TRAY_SIGNAL "NewIcon"',shell_log),shell_log[-4000:]
    assert "UNITYQT_TRAY_SUBSCRIBE_FAILED" not in shell_log
    assert item["iconCenter"]=="#e95420",item
    updated=read("updated")
    assert updated["registered"]==r["registered"],updated
    assert len(updated["panels"])==2,updated
    primary_updated=[s for s in updated["panels"] if s["primary"]]
    assert len(primary_updated)==1 and primary_updated[0]["visible"],updated
    assert len(primary_updated[0]["rows"])==1,updated
    new=primary_updated[0]["rows"][0]
    assert new["key"]==item["key"] and new["pid"]==pid and new["ready"] and new["pixmap"],new
    assert new["iconCenter"]=="#26a69a" and new["iconToken"]!=item["iconToken"],new
    assert all(not s["visible"] and not s["rows"] for s in updated["panels"] if not s["primary"]),updated
    png=(p/"after/tray-updated.png").read_bytes()
    assert png[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",png[16:24])==(2049,36) and png!=data
    assert (p/"indicator-probe.log").read_text().count("fixture tray icon changed")==1
    assert shell_log.count("UNITYQT_TRAY_FETCH")>=2
    print("PASS: native NewIcon signal, same registered item, changed pixmap and rendered capture")
r=read("removed")
if action_gate: assert r.get("staleActivationRejected") is True,r
assert not r["registered"] and all(not s["rows"] and not s["visible"] for s in r["panels"]),r
log=(p/"indicator-probe.log").read_text()
assert "fixture tray available true" in log and "fixture tray hidden" in log,log
assert "registered True removed True" in (p/"tray-watcher-check.log").read_text()
if action_gate:
    assert log.count("fixture tray activated Trigger")==1,log
    assert shell_log.count("UNITYQT_TRAY_ACTIVATION_REPLY")==1,shell_log[-4000:]
    assert "UNITYQT_TRAY_ACTIVATION_FAILED" not in shell_log
    print("PASS: rendered tray delegate routed primary action to Qt fixture; stale key rejected")
if os.environ.get("UNITYQT_TRAY_CONTROLS_GATE")=="1":
    proof=json.loads((p/"after/tray-menu.json").read_text())
    assert proof["class"]=="QMenu" and proof["style"]==proof["applicationStyle"] and proof["paletteMatches"] and proof["exposed"] and proof["dismissed"],proof
    assert any(row["label"]=="ProbeTrayAction" and row["enabled"] for row in proof["rows"]),proof
    for row in proof["rows"]:
        assert row["x"]>=0 and row["y"]>=0 and row["w"]>0 and row["h"]>0,proof
        assert row["x"]+row["w"]<=proof["width"] and row["y"]+row["h"]<=proof["height"],proof
    data=(p/"after/tray-menu.png").read_bytes()
    assert data[:8]==b"\x89PNG\r\n\x1a\n"
    w,h=struct.unpack(">II",data[16:24])
    assert abs(w-proof["width"]*proof["dpr"])<=1 and abs(h-proof["height"]*proof["dpr"])<=1,proof
    assert item["tooltipTitle"]=="UnityPlasma Indicator Fixture" and item["menuPath"].startswith("/"),item
    assert log.count("fixture tray activated MiddleClick")==1 and log.count("fixture tray menu action invoked")==1,log
    assert "fixture tray menu aboutToShow" in log,log
    assert 'UNITYQT_TRAY_ACTION_REPLY "SecondaryActivate"' in shell_log and 'UNITYQT_TRAY_ACTION_REPLY "Scroll"' in shell_log,shell_log[-6000:]
    assert "UNITYQT_TRAY_ACTION_FAILED" not in shell_log and "UNITYQT_TRAY_NATIVE_MENU_OPEN" in shell_log
    assert r["staleControlsRejected"],r
    print("PASS: native tray menu, real middle-click and context action, scroll protocol reply, tooltip model and stale rejection")
print("PASS: owned watcher, real Qt tray registration, decoded pixmap on primary panel only, removal")
