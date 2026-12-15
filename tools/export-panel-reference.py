#!/usr/bin/env python3
"""Export original panel code and artwork for local analysis, not redistribution."""
import hashlib, pathlib, shutil, subprocess, sys, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
cache = root / "reference/cache"
out = pathlib.Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=False)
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
    for pattern in ("panel/*", "unity-shared/PanelStyle.*", "unity-shared/*Settings*", "unity-shared/*Style*", "unity-shared/*WindowButton*", "resources/*panel*", "resources/*window*button*", "tests/test_panel_style.cpp", "tests/test_panel_view.cpp", "COPYING*", "debian/copyright"):
        wanted.update(p for p in src.glob(pattern) if p.is_file())
    for path in sorted(wanted):
        rel = path.relative_to(src)
        dest = out / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, dest)
        print(hashlib.sha256(dest.read_bytes()).hexdigest(), rel)
    for needed in ("unity-shared/PanelStyle.cpp", "panel/PanelView.cpp", "resources/refine_gradient_panel.png", "resources/refine_gradient_panel_single_column.png"):
        if not (out / needed).is_file():
            raise SystemExit("Missing required source: " + needed)
