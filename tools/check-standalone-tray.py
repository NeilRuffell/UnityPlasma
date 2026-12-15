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
print("PASS: owned watcher, real Qt tray registration, decoded pixmap on primary panel only, removal")
