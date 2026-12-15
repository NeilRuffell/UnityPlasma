#!/usr/bin/env python3
import json,pathlib,struct,sys
p=pathlib.Path(sys.argv[1])
def row(n):return json.loads((p/"after"/f"dash-{n}.json").read_text())
for n in (2,4,6):
    r=row(n)
    assert r["action"]=="observe" and r["visible"] and r["exposed"],r
    assert abs(r["dpr"]-1.5)<.01,r
    data=(p/"after"/f"dash-{n}.png").read_bytes()
    assert data[:8]==b"\x89PNG\r\n\x1a\n"
    assert struct.unpack(">II",data[16:24])==(1350,855),r
a,b,c=(row(n) for n in (2,4,6))
assert a["count"]>1 and a["results"]==a["count"] and a["fixture"],a
assert b["count"]==a["count"] and b["results"]==1 and b["fixture"],b
assert c["count"]==a["count"] and c["results"]==0 and not c["fixture"],c
r=row(9)
assert not r["visible"] and r["launchStatus"]=="started",r
expected=json.loads((p/"dash-expected-environment.json").read_text())
actual=json.loads((p/"dash-launched-environment.json").read_text())
assert actual==expected,(expected,actual)
print("PASS: independent Dash catalog, unique filter, empty search, capture dimensions, KIO launch and private application environment",a["count"])
