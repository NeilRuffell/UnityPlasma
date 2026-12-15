#!/usr/bin/env python3
"""Stage the same panel package for the Qt fixture and native containment.

The historical source specifies a horizontally repeated physical Cairo strip.
Generate candidate pixels from the CSS color and HSL shade factors, independently
of any GTK reference PNG. The one-row frame and pixel-center sampling are the
modern physical-DPR adaptation already measured by the reference probe.
"""
import colorsys
import hashlib
import json
import pathlib
import struct
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
BASE = (60, 59, 55)
START, END, BORDER = 1.5, 1.04, 1.6
MAX_HEIGHT = 192

def shade(factor):
    h, l, s = colorsys.rgb_to_hls(*(v/255 for v in BASE))
    return tuple(255*v for v in colorsys.hls_to_rgb(
        h, min(1, l*factor), min(1, s*factor)))

def strip(height):
    a, b, border = (shade(f) for f in (START, END, BORDER))
    rows = []
    for y in range(height):
        rgb = border if y == 0 else tuple(
            x+(w-x)*(y+0.5)/height for x,w in zip(a,b))
        rows.append(bytes(max(0, min(255, round(v))) for v in rgb))
    def chunk(kind, data):
        return struct.pack(">I", len(data))+kind+data+struct.pack(">I", zlib.crc32(kind+data)&0xffffffff)
    return (b"\x89PNG\r\n\x1a\n"
            +chunk(b"IHDR",struct.pack(">IIBBBBB",1,height,8,2,0,0,0))
            +chunk(b"IDAT",zlib.compress(b"".join(b"\0"+row for row in rows),9))
            +chunk(b"IEND",b""))

def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_bytes() == data:
        return
    tmp = path.with_suffix(path.suffix+".tmp")
    tmp.write_bytes(data)
    tmp.replace(path)

def main():
    if len(sys.argv)!=2:
        raise SystemExit("usage: stage-panel.py DESTINATION")
    src = ROOT/"containments/panel"
    dst = pathlib.Path(sys.argv[1]).resolve()
    if dst == src or src in dst.parents:
        raise SystemExit("Refusing to stage into source directory")
    for p in sorted(src.rglob("*")):
        if p.is_file():
            write(dst/p.relative_to(src),p.read_bytes())
    assets = dst/"contents/ui/generated"
    hashes = {}
    for h in range(1,MAX_HEIGHT+1):
        name=f"panel-{h}.png"
        data=strip(h)
        write(assets/name,data)
        hashes[name]=hashlib.sha256(data).hexdigest()
    manifest={"source":"Xenial Ambiance apps/unity.css", "base_rgb":BASE,
              "shade_factors":[START,END,BORDER], "physical_heights":[1,MAX_HEIGHT],
              "sha256":hashes}
    write(assets/"manifest.json",(json.dumps(manifest,indent=2,sort_keys=True)+"\n").encode())
    print("Staged",len(hashes),"physical-height strips at",dst)

if __name__ == "__main__":
    main()
