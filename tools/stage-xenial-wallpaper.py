#!/usr/bin/env python3
"""Stage the verified Xenial default wallpaper for one disposable preview."""
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
PACKAGE = "ubuntu-wallpapers"
VERSION = "16.04.1-0ubuntu1"
DEB_NAME = "ubuntu-wallpapers_16.04.1-0ubuntu1_all.deb"
DEB_URL = "https://archive.ubuntu.com/ubuntu/pool/main/u/ubuntu-wallpapers/" + DEB_NAME
DEB_SHA = "a5ef223ac312059c807a3e4be291ef248ae749781269dba42b5bbf5333146b45"
DEB_SIZE = 3445656
IMAGE = "usr/share/backgrounds/warty-final-ubuntu.png"
IMAGE_SHA = "1bb17dfa4b0e9dfedc8726334c922c26339201e1d09e00b141ae9d39ea80e261"
IMAGE_SIZE = 2644450
COPYRIGHT = "usr/share/doc/ubuntu-wallpapers/copyright"
COPYRIGHT_SHA = "07f20a304473a1cc83bf836cef7ab084e5aaf2b5cabd7a161ca8972b4c4d251e"
SETTINGS_SHA = "6601c8c59f8967202a6d0b1caff65da7820be60cf3f463853151e4e01fc5c23d"

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def matches(path, expected, size):
    return (path.is_file() and not path.is_symlink()
            and path.stat().st_size == size and sha(path) == expected)

def main():
    assets, evidence = (pathlib.Path(arg).resolve() for arg in sys.argv[1:])
    for path, parent in ((assets, ROOT / "sandbox"), (evidence, ROOT / "evidence")):
        if parent not in path.parents or not path.is_dir():
            raise SystemExit("Refusing non-disposable staging path")
    dest = assets / DEB_NAME
    origin = DEB_URL
    # Reuse only a byte-identical archive from a previous local inventory.
    for cached in sorted((ROOT / "sandbox").glob("xenial-reference-*/" + DEB_NAME)):
        if matches(cached, DEB_SHA, DEB_SIZE):
            shutil.copyfile(cached, dest)
            origin = str(cached)
            break
    else:
        with urllib.request.urlopen(DEB_URL, timeout=45) as response, dest.open("xb") as out:
            if not response.geturl().startswith("https://"):
                raise ValueError("HTTPS downgrade refused")
            shutil.copyfileobj(response, out)
    if not matches(dest, DEB_SHA, DEB_SIZE):
        raise ValueError("Pinned historical wallpaper package mismatch")
    for field, value in (("Package", PACKAGE), ("Version", VERSION), ("Architecture", "all")):
        actual = subprocess.check_output(["dpkg-deb", "-f", str(dest), field], text=True).strip()
        if actual != value:
            raise ValueError("Package identity mismatch: " + field)
    extracted = assets / "wallpaper-payload"
    extracted.mkdir()
    subprocess.run(["dpkg-deb", "-x", str(dest), str(extracted)], check=True)
    image = extracted / IMAGE
    license_file = extracted / COPYRIGHT
    if not matches(image, IMAGE_SHA, IMAGE_SIZE):
        raise ValueError("Original wallpaper payload mismatch")
    if not matches(license_file, COPYRIGHT_SHA, 2227):
        raise ValueError("Original copyright payload mismatch")
    # Include the unmodified original in evidence for independent visible-region comparison.
    shutil.copyfile(image, evidence / "xenial-wallpaper-original.png")
    shutil.copyfile(license_file, evidence / "xenial-wallpaper-copyright.txt")
    (evidence / "xenial-wallpaper-provenance.json").write_text(json.dumps({
        "package": PACKAGE, "version": VERSION, "package_sha256": DEB_SHA,
        "package_size": DEB_SIZE, "acquired_from": origin,
        "authentication_evidence": "unityplasma-xenial-reference-UDeHYAww.zip at af6bf0301ff40d204a1b99dbbd2b4ec2217f1910",
        "payload": IMAGE, "payload_sha256": IMAGE_SHA, "payload_size": IMAGE_SIZE,
        "copyright_sha256": COPYRIGHT_SHA, "license": "CC-BY-SA-3.0",
        "source_default": "ubuntu-settings 15.10.8, org.gnome.desktop.background picture-uri",
        "source_settings_sha256": SETTINGS_SHA, "source_wallpaper_options": "zoom",
        "candidate_fill_mode": "Qt Quick Image.PreserveAspectCrop (2)",
    }, indent=2) + "\n")
    uri = image.as_uri()
    # Use the Plasma scripting API, not host config files or a custom renderer.
    script = """
var image = %s;
var list = desktops();
if (list.length < 1) throw new Error("No desktop containment");
for (var i = 0; i < list.length; ++i) {
    var desktop = list[i];
    desktop.wallpaperPlugin = "org.kde.image";
    desktop.currentConfigGroup = ["Wallpaper", "org.kde.image", "General"];
    desktop.writeConfig("Image", image);
    desktop.writeConfig("FillMode", 2);
    desktop.writeConfig("Blur", false);
    if (String(desktop.readConfig("Image", "")) !== image ||
        Number(desktop.readConfig("FillMode", -1)) !== 2)
        throw new Error("Wallpaper configuration readback mismatch");
    desktop.reloadConfig();
}
print("UNITY_XENIAL_WALLPAPER_CONFIGURED " + list.length + " " + image);
""" % json.dumps(uri)
    (assets / "xenial-wallpaper.js").write_text(script)
    print("Verified", VERSION, IMAGE_SHA, uri)

if __name__ == "__main__":
    main()
