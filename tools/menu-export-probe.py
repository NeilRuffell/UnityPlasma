#!/usr/bin/env python3
"""Inspect and exercise only the known disposable Qt fixture on the private bus."""
import os, pathlib, re, subprocess, sys, time
out=pathlib.Path(sys.argv[1])
bus=os.environ.get("DBUS_SESSION_BUS_ADDRESS","")
if not bus or bus==os.environ.get("UNITY_HOST_BUS",""):
    raise SystemExit("Refusing host bus")
log=out/"menu-probe.log"
signals=out/"menu-dbus-signals.log"
def read(p):
    return p.read_text(errors="replace") if p.exists() else ""
def wait_for(fn,seconds):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        value=fn()
        if value:
            return value
        time.sleep(.1)
    raise RuntimeError("Timed out waiting for fixture evidence")
service=wait_for(lambda: re.search(r"^UNITY_MENU_BUS (:\d+\.\d+)$",read(log),re.M),4).group(1)
def paths():
    # Only paths advertised by the fixture's own unique bus name.
    return re.findall(r"sender="+re.escape(service)+r" .*?path=(/MenuBar/\d+);",read(signals))
path=wait_for(lambda: paths(),3)[0]
def call(path,method,*args):
    result=subprocess.run(["gdbus","call","--session","--timeout","3","--dest",service,
        "--object-path",path,"--method","com.canonical.dbusmenu."+method,*args],
        capture_output=True,text=True,timeout=5)
    if result.returncode:
        raise RuntimeError(result.stderr)
    return result.stdout
def layout(name,path):
    text=call(path,"GetLayout","0","-1","['label', 'enabled', 'visible']")
    (out/("export-"+name+".txt")).write_text(text)
    print(name, text,flush=True)
    return text
first=layout("initial",path)
if "ProbeFile" not in first or "ProbeEdit" not in first or "ProbeOpen" not in first:
    raise SystemExit("Initial exported labels missing")
# The fixture contains a single leaf labelled ProbeOpen. Parse its item id
# from gdbus GVariant output, not from a fixed integer or unrelated service.
match=re.search(r"\(\s*(?:int32\s+)?(\d+),\s*\{\s*'label':\s*<'ProbeOpen'>",first)
if not match:
    raise SystemExit("Could not resolve ProbeOpen item ID from exported layout")
item=match.group(1)
print("Dispatch fixture leaf",item,flush=True)
call(path,"Event",item,"clicked","<int32 0>","0")
wait_for(lambda:"probe action invoked" in read(log),3)
print("Fixture action callback verified (direct D-Bus, not panel pointer)",flush=True)
wait_for(lambda:"menu fixture renamed" in read(log),8)
time.sleep(.4)
second=layout("rename",path)
print("Top-level rename exported:", "ProbeView" in second and "ProbeEdit" not in second,flush=True)
print("Leaf rename exported:", "ProbeOpenUpdated" in second,flush=True)
wait_for(lambda:"menu fixture rebuilt" in read(log),12)
time.sleep(.4)
newpaths=paths()
if not newpaths: raise SystemExit("No menu path after rebuild")
third=layout("rebuilt",newpaths[-1])
if "ProbeTools" not in third or "ProbeEdit" in third or "ProbeView" in third:
    raise SystemExit("Structural update missing in exporter")
print("Structural update exported",flush=True)
