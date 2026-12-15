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
def call(path,method,*args):
    result=subprocess.run(["gdbus","call","--session","--timeout","3","--dest",service,
        "--object-path",path,"--method","com.canonical.dbusmenu."+method,"--",*args],
        capture_output=True,text=True,timeout=5)
    if result.returncode:
        raise RuntimeError(result.stderr)
    return result.stdout
def imported_paths():
    # Prefer the path actually queried by the importer, since Qt may replace
    # its initial MenuBar object before the application is shown.
    lines=read(signals).splitlines()
    return [m.group(1) for line in lines if "destination="+service+" " in line
        and "member=GetLayout" in line
        for m in [re.search(r"path=(/MenuBar/\d+);",line)] if m]
def resolve_layout(required, seconds=3):
    deadline=time.monotonic()+seconds
    errors=[]
    while time.monotonic()<deadline:
        candidates=list(dict.fromkeys(reversed(imported_paths()+paths())))
        for candidate in candidates:
            try:
                value=call(candidate,"GetLayout","int32 0","int32 -1","['label', 'enabled', 'visible']")
                if all(label in value for label in required):
                    return candidate,value
            except RuntimeError as e:
                errors.append(str(e))
        time.sleep(.15)
    raise RuntimeError("No live fixture layout containing "+repr(required)+": "+repr(errors[-3:]))
def layout(name,required):
    path,text=resolve_layout(required)
    (out/("export-"+name+".txt")).write_text(text)
    print(name, text,flush=True)
    return path,text
path,first=layout("initial",["ProbeFile","ProbeEdit","ProbeOpen"])
if "ProbeFile" not in first or "ProbeEdit" not in first or "ProbeOpen" not in first:
    raise SystemExit("Initial exported labels missing")
# The fixture contains a single leaf labelled ProbeOpen. Parse its item id
# from gdbus GVariant output, not from a fixed integer or unrelated service.
matches=[m.group(1) for m in re.finditer(r"\(\s*(?:int32\s+)?(\d+),\s*\{([^{}]*)\}",first)
    if re.search(r"'label':\s*<'ProbeOpen'>",m.group(2))]
if len(matches)!=1:
    raise SystemExit("Could not uniquely resolve ProbeOpen item ID from exported layout")
item=matches[0]
print("Dispatch fixture leaf",item,flush=True)
call(path,"Event",item,"clicked","<int32 0>","0")
wait_for(lambda:"probe action invoked" in read(log),3)
print("Fixture action callback verified (direct D-Bus, not panel pointer)",flush=True)
wait_for(lambda:"menu fixture renamed" in read(log),8)
time.sleep(.4)
path,second=layout("rename",["ProbeFile","ProbeOpenUpdated"])
print("Top-level rename exported:", "ProbeView" in second and "ProbeEdit" not in second,flush=True)
print("Leaf rename exported:", "ProbeOpenUpdated" in second,flush=True)
wait_for(lambda:"menu fixture rebuilt" in read(log),12)
time.sleep(.4)
path,third=layout("rebuilt",["ProbeFile","ProbeTools"])
if "ProbeTools" not in third or "ProbeEdit" in third or "ProbeView" in third:
    raise SystemExit("Structural update missing in exporter")
print("Structural update exported",flush=True)
