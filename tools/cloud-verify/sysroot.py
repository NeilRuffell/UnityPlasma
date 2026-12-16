#!/usr/bin/env python3
"""Resolve and extract Ubuntu packages (no install) into a sysroot for compile/link checks."""
import re,subprocess,sys,pathlib,urllib.request
apt=pathlib.Path(sys.argv[1]); root=pathlib.Path(sys.argv[2]); wanted=sys.argv[3:]
pk={}
for f in ["stonking.pkgs","stonking-updates.pkgs"]:
    p=apt/f
    if not p.exists(): continue
    cur={}
    for line in p.read_text(errors="replace").split("\n")+[""]:
        if not line:
            if "Package" in cur: pk[cur["Package"]]=cur
            cur={};continue
        if line[0]==" ": continue
        k,_,v=line.partition(": "); cur[k]=v
prov={}
for n,d in pk.items():
    for x in d.get("Provides","").split(","):
        x=x.strip().split(" ")[0]
        if x: prov.setdefault(x,n)
skip=re.compile(r"^(libc6|libgcc|libstdc\+\+|perl|python3|dpkg|debconf|cmake|gcc|g\+\+|cpp|make|pkgconf|pkg-config|libc-dev|linux-libc-dev|libc6-dev|init-system|adduser|systemd|dbus|qt6-base-dev-tools|qmake6|fontconfig-config|xkb-data|libgl1-mesa-dri|mesa|sensible-utils|ucf|lsb-base|kwin-common|kwin-data|kwin-wayland|kwin-style-breeze|plasma|kde-style|breeze|libkf6.*-data|hicolor|libqt6.*-plugins|xwayland|libkdecorations3.*-bin)")
seen=set(); order=[]
def add(n):
    if n not in pk: n=prov.get(n,n)
    if n in seen or n not in pk: return
    if skip.match(n): return
    seen.add(n); order.append(n)
    for dep in pk[n].get("Depends","").split(","):
        alt=dep.split("|")[0].strip().split(" ")[0].split(":")[0]
        if alt: add(alt)
for w in wanted: add(w)
root.mkdir(parents=True,exist_ok=True); cache=apt/"debs"; cache.mkdir(exist_ok=True)
for n in order:
    fn=pk[n]["Filename"]; deb=cache/pathlib.Path(fn).name
    if not deb.exists():
        urllib.request.urlretrieve("https://archive.ubuntu.com/ubuntu/"+fn,deb)
    subprocess.run(["dpkg-deb","-x",str(deb),str(root)],check=True)
print(len(order),"packages:"," ".join(order))
