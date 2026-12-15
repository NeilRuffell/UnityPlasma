#!/usr/bin/env python3
import pathlib,re,sys,time
root=pathlib.Path(sys.argv[1])
start=int((root/"indicator-start.txt").read_text())
end=int((root/"indicator-end.txt").read_text())
data=(root/"plasmashell.log").read_text(errors="replace")
rows=re.findall(r"UNITY_INDICATOR_CAPTURE (\d+) (\d\d:\d\d) (indicator-[\d-]+\.png) true",data)
valid=[]
for ts,label,name in rows:
    epoch=int(ts)
    if not (start<=epoch<=end): continue
    if label!=time.strftime("%H:%M",time.localtime(epoch)):
        raise SystemExit("Clock mismatch "+str((ts,label)))
    if not (root/name).is_file(): raise SystemExit("Missing captured frame "+name)
    valid.append(epoch)
print("Valid native clock frames:",len(valid),"distinct seconds:",len(set(valid)))
if len(set(valid))<3: raise SystemExit("Insufficient live clock samples")
