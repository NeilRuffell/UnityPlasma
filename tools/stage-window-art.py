#!/usr/bin/env python3
"""Stage original Ambiance Unity window artwork locally from the pinned theme."""
import hashlib,json,pathlib,shutil,subprocess,sys,tempfile
root=pathlib.Path(__file__).resolve().parents[1]
pkg=root/"reference/cache/light-themes_14.04+16.04.20160415-0ubuntu1_all.deb"
digest="2da7394bdf41800004feb9d452d2a8370d98def7d279187188e12655e43f8887"
if not pkg.is_file() or hashlib.sha256(pkg.read_bytes()).hexdigest()!=digest:
    raise SystemExit("Missing or changed pinned light-themes package; run qualify-reference.sh")
dst=pathlib.Path(sys.argv[1])/"contents/ui/generated/buttons"
evidence=pathlib.Path(sys.argv[2])
dst.mkdir(parents=True,exist_ok=True)
evidence.mkdir(parents=True,exist_ok=False)
files,manifest={},{}
with tempfile.TemporaryDirectory() as temp:
    subprocess.run(["dpkg-deb","-x",str(pkg),temp],check=True)
    theme=pathlib.Path(temp)/"usr/share/themes/Ambiance/unity"
    print("Original artwork inventory:",*[p.name for p in sorted(theme.glob("*"))],sep="\n")
    for role in ("close","minimize","unmaximize"):
        for state in ("","_focused_prelight","_focused_pressed","_unfocused"):
            base=role+state
            matches=[theme/(base+ext) for ext in (".svg",".png") if (theme/(base+ext)).is_file()]
            if not matches:
                raise SystemExit("Missing original theme asset: "+base)
            p=matches[0]
            data=p.read_bytes()
            (dst/p.name).write_bytes(data)
            (evidence/p.name).write_bytes(data)
            files[base]=p.name
            manifest[base]={"file":p.name,"sha256":hashlib.sha256(data).hexdigest()}
    (dst/"assets.js").write_text(".pragma library\nvar files = "+json.dumps(files,sort_keys=True)+"\n")
    (evidence/"manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
