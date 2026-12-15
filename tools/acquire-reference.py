#!/usr/bin/env python3
"""Fetch the pinned Debian source package; verify advertised hashes, retain provenance."""
import hashlib
import pathlib
import re
import subprocess
import sys
import urllib.request

root = pathlib.Path(__file__).resolve().parents[1]
cache = root / "reference" / "cache"
cache.mkdir(parents=True, exist_ok=True)
base = "https://archive.ubuntu.com/ubuntu/pool/main/u/unity/"
version = "7.4.5+16.04.20190312-0ubuntu1"
dsc = "unity_" + version + ".dsc"
def fetch(name):
    path = cache / name
    if not path.exists():
        with urllib.request.urlopen(base + name, timeout=60) as response:
            content = response.read()
        tmp = path.with_suffix(path.suffix + ".partial")
        tmp.write_bytes(content)
        tmp.replace(path)
    return path
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
descriptor = fetch(dsc)
print("descriptor", base+dsc, sha(descriptor), flush=True)
section = re.search(r"(?m)^Checksums-Sha256:\s*\n((?:[ \t]+[^\n]+\n)+)", descriptor.read_text())
if not section:
    raise SystemExit("Missing SHA256 section")
names = []
for line in section.group(1).splitlines():
    expected, size, name = line.split()
    if pathlib.PurePath(name).name != name or not name.startswith("unity_"):
        raise SystemExit("Unexpected source member")
    path = fetch(name)
    if path.stat().st_size != int(size) or sha(path) != expected:
        raise SystemExit("Source checksum mismatch: " + name)
    print(expected, size, base+name, flush=True)
    names.append(name)
if len(names) < 2:
    raise SystemExit("Incomplete source package")
target = cache / "unity-source"
# Extract to a fresh temporary directory; never trust stale partial extraction.
import tempfile
with tempfile.TemporaryDirectory(dir=cache) as td:
    dest = pathlib.Path(td) / "source"
    subprocess.run(["dpkg-source", "-x", str(descriptor), str(dest)], check=True)
    for path in sorted(dest.rglob("*")):
        if path.is_file() and any("panel" in part.lower() for part in path.relative_to(dest).parts):
            print(sha(path), path.relative_to(dest))
    # Keep source inputs cached; extracted tree is deliberately ephemeral.
