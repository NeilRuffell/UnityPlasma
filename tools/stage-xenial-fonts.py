#!/usr/bin/env python3
"""Stage original Ubuntu 0.83 font files for a private preview, not host installation."""
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import urllib.request
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[1]
PACKAGE = "ttf-ubuntu-font-family"
VERSION = "1:0.83-0ubuntu2"
NAME = "ttf-ubuntu-font-family_0.83-0ubuntu2_all.deb"
URL = "https://archive.ubuntu.com/ubuntu/pool/main/u/ubuntu-font-family-sources/" + NAME
SHA = "7c7b722bc96a709badcd28ed54e14d4bcea601c3d6951a20f3b3e81c2b41a24c"
SIZE = 1384340
FONT_PATH = "usr/share/fonts/truetype/ubuntu-font-family"
PINS = {
    "Ubuntu-R.ttf": ("52c1afa489ae7bfd893af6cdd9f1af258005703600449e70d338caabcff507e5", 353824),
    "Ubuntu-B.ttf": ("c90e629e932f768909bdce1481ccd259d8aff1490a4bc1cf94d5413492317336", 333612),
    "UbuntuMono-R.ttf": ("b35dd9d2131d5d83a9b87fe9ad22c6288fa3d17688d43302c14da29812417d63", 205748),
}
COPYRIGHT = "usr/share/doc/ttf-ubuntu-font-family/copyright"
LICENSE_SHA = "092652b9500e398eb13dc906125d57e0886dd2f1fc5f4afe92ff0d52ffe7f5fa"

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def matches(path, sha, size):
    return path.is_file() and not path.is_symlink() and path.stat().st_size == size and digest(path) == sha

def main():
    assets, evidence = (pathlib.Path(arg).resolve() for arg in sys.argv[1:])
    for path, parent in ((assets, ROOT / "sandbox"), (evidence, ROOT / "evidence")):
        if parent not in path.parents or not path.is_dir():
            raise SystemExit("Refusing non-disposable staging path")
    deb = assets / NAME
    origin = URL
    for cached in sorted((ROOT / "sandbox").glob("xenial-reference-*/" + NAME)):
        if matches(cached, SHA, SIZE):
            shutil.copyfile(cached, deb)
            origin = str(cached)
            break
    else:
        with urllib.request.urlopen(URL, timeout=45) as response, deb.open("xb") as out:
            if not response.geturl().startswith("https://"):
                raise ValueError("HTTPS downgrade refused")
            shutil.copyfileobj(response, out)
    if not matches(deb, SHA, SIZE):
        raise ValueError("Pinned original font package mismatch")
    for key, value in (("Package", PACKAGE), ("Version", VERSION), ("Architecture", "all")):
        if subprocess.check_output(["dpkg-deb", "-f", str(deb), key], text=True).strip() != value:
            raise ValueError("Package identity mismatch: " + key)
    payload = assets / "font-payload"
    payload.mkdir()
    subprocess.run(["dpkg-deb", "-x", str(deb), str(payload)], check=True)
    font_dir = assets / "historical-fonts"
    font_dir.mkdir()
    source = payload / FONT_PATH
    for name, (sha, size) in PINS.items():
        if not matches(source / name, sha, size):
            raise ValueError("Original font payload mismatch: " + name)
    # Keep the complete authenticated family, including italic and other weights.
    fonts = {}
    for path in sorted(source.glob("*.ttf")):
        if path.is_symlink() or not path.is_file():
            raise ValueError("Unexpected font payload")
        shutil.copyfile(path, font_dir / path.name)
        fonts[path.name] = {"sha256": digest(path), "size": path.stat().st_size}
    license_file = payload / COPYRIGHT
    if not matches(license_file, LICENSE_SHA, 5371):
        raise ValueError("Original font copyright mismatch")
    shutil.copyfile(license_file, font_dir / "copyright")
    shutil.copyfile(license_file, evidence / "xenial-font-copyright.txt")
    # Keep native system fallback and config rules, but prefer only these Ubuntu
    # and Ubuntu Mono files. Fontconfig acceptfont takes precedence over rejectfont.
    config = ET.Element("fontconfig")
    ET.SubElement(config, "include").text = "/etc/fonts/fonts.conf"
    ET.SubElement(config, "dir").text = str(font_dir)
    select = ET.SubElement(config, "selectfont")
    accept = ET.SubElement(select, "acceptfont")
    ET.SubElement(accept, "glob").text = str(font_dir / "*.ttf")
    reject = ET.SubElement(select, "rejectfont")
    for family in ("Ubuntu", "Ubuntu Mono"):
        pattern = ET.SubElement(reject, "pattern")
        element = ET.SubElement(pattern, "patelt", name="family")
        ET.SubElement(element, "string").text = family
    config_bytes = b'<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">\n' + ET.tostring(config, encoding="utf-8") + b"\n"
    (font_dir / "fonts.conf").write_bytes(config_bytes)
    (evidence / "xenial-fontconfig.conf").write_bytes(config_bytes)
    (evidence / "xenial-font-provenance.json").write_text(json.dumps({
        "package": PACKAGE, "version": VERSION, "package_sha256": SHA,
        "package_size": SIZE, "acquired_from": origin, "fonts": fonts,
        "license": "Ubuntu Font Licence 1.0", "copyright_sha256": LICENSE_SHA,
        "authenticated_inventory": "unityplasma-xenial-reference-UDeHYAww.zip",
        "defaults": {"interface": "Ubuntu 11", "monospace": "Ubuntu Mono 13",
                     "window_title": "Ubuntu Bold 11"},
    }, indent=2) + "\n")
    print("Staged", len(fonts), "authenticated fonts; no font bytes in evidence archive")

if __name__ == "__main__":
    main()
