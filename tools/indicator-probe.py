#!/usr/bin/env python3
"""Observe the private session's watcher, never dispatch to host tray items."""
import os,pathlib,re,subprocess,sys,time
root=pathlib.Path(sys.argv[1])
pid=int(sys.argv[2])
bus=os.environ.get("DBUS_SESSION_BUS_ADDRESS","")
if not bus or bus==os.environ.get("UNITY_HOST_BUS",""): raise SystemExit("Refusing host bus")
def call(dest,path,method,*args):
    p=subprocess.run(["gdbus","call","--session","--timeout","2","--dest",dest,
        "--object-path",path,"--method",method,"--",*args],capture_output=True,text=True,timeout=4)
    if p.returncode: raise RuntimeError(p.stderr.strip())
    return p.stdout
def registered():
    value=call("org.kde.StatusNotifierWatcher","/StatusNotifierWatcher","org.freedesktop.DBus.Properties.Get",
        "org.kde.StatusNotifierWatcher","RegisteredStatusNotifierItems")
    matches=[]
    for item in re.findall(r"'([^']+)'",value):
        service=item.split("/",1)[0]
        if not service or (not service.startswith(":") and "." not in service): continue
        try:
            owner=call("org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus.GetConnectionUnixProcessID",service)
        except RuntimeError: continue
        if re.search(r"\b"+str(pid)+r"\b",owner): matches.append(item)
    return matches
seen=False; removed=False; previous=None
deadline=time.monotonic()+(22 if os.environ.get("UNITYQT_TRAY_CONTROLS_GATE")=="1" else 14)
while time.monotonic()<deadline:
    try:
        items=registered()
        if items!=previous:
            print("fixture registrations",int(time.time()),items,flush=True)
            previous=items
        if items: seen=True
        if seen and not items: removed=True;break
    except (RuntimeError,subprocess.TimeoutExpired) as e:
        print("watcher query:",e,flush=True)
    time.sleep(.25)
print("registered",seen,"removed",removed,flush=True)
if not(seen and removed): raise SystemExit("Fixture watcher lifecycle not qualified")
