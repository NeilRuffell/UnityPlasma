#!/usr/bin/env python3
"""Export pinned Unity launcher references and stage original assets locally."""
import hashlib, pathlib, shutil, subprocess, sys, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
cache = root / "reference/cache"
out = pathlib.Path(sys.argv[1]).resolve()
package = pathlib.Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=False)
if package.exists():
    raise SystemExit("Use a fresh launcher staging directory")
shutil.copytree(root / "containments/launcher", package)
assets = package / "contents/ui/generated"
assets.mkdir(parents=True)
import json
pins = {
    "unity_7.4.5+16.04.20190312-0ubuntu1.dsc": "515fed27408feb5f57b7d1c3e89c0171d2b1b5f8ccd8cb7b19c32bad8b0af43d",
    "unity_7.4.5+16.04.20190312.orig.tar.gz": "8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150",
    "unity_7.4.5+16.04.20190312-0ubuntu1.diff.gz": "ccaf56725aeab930f669649b8f1b7985e8182641333291a7ccf7779e24732182",
}
for name, digest in pins.items():
    path = cache / name
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise SystemExit("Reference input drift: " + name)
with tempfile.TemporaryDirectory() as td:
    src = pathlib.Path(td) / "unity"
    subprocess.run(["dpkg-source", "-x", str(cache / next(iter(pins))), str(src)], check=True)
    wanted = set()
    for pattern in ("launcher/**/*.cpp", "launcher/**/*.h", "unity-shared/*IconRenderer*", "unity-shared/UnitySettings.*", "resources/*launcher*", "resources/*round*", "dash/*.cpp", "dash/*.h", "resources/*dash*", "resources/*lens*", "tests/test_launcher*", "COPYING*", "debian/copyright", "unityshell.xml.in", "plugins/unityshell/*.xml.in"):
        wanted.update(p for p in src.glob(pattern) if p.is_file())
    for path in sorted(wanted):
        rel = path.relative_to(src)
        dest = out / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, dest)
        print(hashlib.sha256(dest.read_bytes()).hexdigest(), rel)
    # Source package resources are preferred. Do not silently substitute modern artwork.
    lookup = {
        "dash": ["launcher_bfb.png", "launcher_bfb.svg"],
        "back": ["launcher_icon_back_54.svg", "launcher_icon_back_54.png"],
        "edge": ["launcher_icon_edge_54.svg", "launcher_icon_edge_54.png"],
        "shine": ["launcher_icon_shine_54.svg", "launcher_icon_shine_54.png", "round_shine_54x54.png"],
        "shadow": ["launcher_icon_shadow_62.svg", "launcher_icon_shadow_62.png"],
        "glow": ["launcher_icon_glow_62.svg", "launcher_icon_glow_62.png", "round_glow_62x62.png"],
        "running": ["launcher_arrow_ltr_19.svg"],
        "pip": ["launcher_pip_ltr_19.svg"],
        "active": ["launcher_arrow_rtl_19.svg"],
    }
    urls, manifest = {}, {}
    for role, names in lookup.items():
        matches = [src/"resources"/name for name in names if (src/"resources"/name).is_file()]
        if not matches:
            # Some exact Xenial artwork is delivered by the theme package, not Unity.
            # Preserve missing status rather than inventing a substitute.
            print("MISSING original asset", role, names)
            urls[role] = ""
            continue
        p = matches[0]
        data = p.read_bytes()
        dest = assets / p.name
        dest.write_bytes(data)
        urls[role] = p.name
        manifest[role] = {"source": str(p.relative_to(src)), "sha256": hashlib.sha256(data).hexdigest()}
    (assets/"assets.js").write_text(".pragma library\nvar files = "+json.dumps(urls,sort_keys=True)+"\n")
    (out/"asset-manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    # Keep a copy of selected originals with evidence even if some roles are absent.
    shutil.copytree(assets,out/"staged-assets")
    for needed in ("launcher/Launcher.cpp", "unity-shared/UnitySettings.cpp"):
        if not (out / needed).is_file():
            raise SystemExit("Missing required source: "+needed)
    for role in ("dash","back","edge","shine","shadow","running","active","pip"):
        if not urls[role]:
            raise SystemExit("Missing original artwork: "+role)
