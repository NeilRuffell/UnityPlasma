#!/usr/bin/env python3
"""Read-only historical package acquisition. Never run apt or install packages."""
import gzip
import hashlib
import json
import lzma
import pathlib
import re
import shutil
import subprocess
import sys
import urllib.request
from xenial_signature import verified_signers

OUT, CACHE = (pathlib.Path(arg).resolve() for arg in sys.argv[1:])
KEYRING = pathlib.Path("/usr/share/keyrings/ubuntu-archive-keyring.gpg")
MIRRORS = (
    "https://archive.ubuntu.com/ubuntu",
    "https://old-releases.ubuntu.com/ubuntu",
)
SUITES = ("xenial", "xenial-updates")
REQUIRED = ("light-themes", "ubuntu-mono", "humanity-icon-theme",
            "ttf-ubuntu-font-family", "ubuntu-wallpapers", "ubuntu-settings")
OPTIONAL = ("ubuntu-wallpapers-xenial", "unity-asset-pool", "ubuntu-artwork",
            "adwaita-icon-theme")

def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def get(url, path):
    print("GET", url, flush=True)
    with urllib.request.urlopen(url, timeout=45) as response, path.open("wb") as stream:
        if not response.geturl().startswith("https://"):
            raise ValueError("HTTPS downgrade refused")
        shutil.copyfileobj(response, stream)
    return path

def check(path, sha, size):
    if not re.fullmatch(r"[0-9a-f]{64}", sha) or path.stat().st_size != int(size) or digest(path) != sha:
        raise ValueError("Signed index digest/size mismatch: " + path.name)

def fields(text):
    result = {}
    key = None
    for line in text.splitlines():
        if line.startswith((" ", "\t")) and key:
            result[key] += "\n" + line.strip()
        elif ": " in line:
            key, value = line.split(": ", 1)
            result[key] = value
        elif line.endswith(":"):
            key = line[:-1]
            result[key] = ""
    return result

def release(suite):
    """Authenticate archived metadata; age is intentionally not a freshness gate."""
    evidence = OUT / suite
    evidence.mkdir()
    for number, mirror in enumerate(MIRRORS):
        attempt = evidence / ("mirror-" + str(number))
        attempt.mkdir()
        try:
            signed = get(mirror + "/dists/" + suite + "/InRelease", attempt / "InRelease")
            plain = attempt / "Release"
            with (attempt / "gpgv.log").open("w") as log:
                result = subprocess.run(["gpgv", "--status-fd", "1", "--keyring",
                                         str(KEYRING), "--output", str(plain), str(signed)],
                                        stdout=subprocess.PIPE, stderr=log, text=True)
            (attempt / "gpgv-status.txt").write_text(result.stdout)
            (attempt / "gpgv-exit-status.txt").write_text(str(result.returncode) + "\n")
            signers = verified_signers(result.returncode, result.stdout)
            (attempt / "verified-signers.json").write_text(json.dumps(signers, indent=2) + "\n")
            meta = fields(plain.read_text())
            if meta.get("Origin") != "Ubuntu" or meta.get("Codename") != "xenial" or meta.get("Suite") != suite:
                raise ValueError("Wrong signed distribution")
            hashes = {}
            for line in meta["SHA256"].splitlines():
                if line.strip():
                    sha, size, name = line.split()
                    hashes[name] = (sha, size)
            for suffix, decoder in (("xz", lzma.decompress), ("gz", gzip.decompress)):
                name = "main/binary-amd64/Packages." + suffix
                if name in hashes:
                    path = get(mirror + "/dists/" + suite + "/" + name, CACHE / (suite + "." + suffix))
                    check(path, *hashes[name])
                    (attempt / "index.json").write_text(json.dumps({
                        "mirror": mirror, "suite": suite, "path": name,
                        "sha256": hashes[name][0], "size": int(hashes[name][1]),
                        "release_date": meta.get("Date"), "valid_until": meta.get("Valid-Until"),
                        "freshness_policy": "historical archive; signature and digest required, no expiry gate",
                    }, indent=2) + "\n")
                    return mirror, decoder(path.read_bytes()).decode("utf-8", errors="replace")
            raise ValueError("No signed compressed main/amd64 index")
        except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as exc:
            (attempt / "error.txt").write_text(str(exc) + "\n")
            print("FAILED", suite, mirror, exc, flush=True)
    raise SystemExit("No authenticated index for " + suite)

def newer(a, b):
    return subprocess.run(["dpkg", "--compare-versions", a, "gt", b]).returncode == 0

def inventory(root, out):
    """List payload paths, hashes and links without following symlinks."""
    rows = []
    for path in sorted(root.rglob("*")):
        rel = path.relative_to(root).as_posix()
        if path.is_symlink():
            rows.append({"path": rel, "symlink": str(path.readlink())})
        elif path.is_file():
            rows.append({"path": rel, "sha256": digest(path), "size": path.stat().st_size})
            # Small original settings, manifests and copyright text, not binary artwork.
            selected = (rel.startswith("usr/share/glib-2.0/schemas/") or
                        rel.startswith("usr/share/gnome-background-properties/") or
                        rel.startswith("usr/share/gconf/") or
                        path.name == "index.theme" or
                        (rel.startswith("usr/share/doc/") and path.name == "copyright"))
            if selected and path.stat().st_size <= 2 * 1024 * 1024:
                dest = out / "metadata" / rel
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(path, dest)
    (out / "payload.json").write_text(json.dumps(rows, indent=2) + "\n")

def main():
    if not KEYRING.is_file():
        raise SystemExit("Ubuntu archive keyring not installed; no unauthenticated fallback")
    (OUT / "keyring.sha256").write_text(digest(KEYRING) + "\n")
    chosen = {}
    for suite in SUITES:
        mirror, text = release(suite)
        for paragraph in text.split("\n\n"):
            p = fields(paragraph)
            name = p.get("Package")
            if name not in REQUIRED + OPTIONAL or p.get("Architecture") not in ("all", "amd64"):
                continue
            if name not in chosen or newer(p["Version"], chosen[name]["Version"]):
                chosen[name] = dict(p, mirror=mirror, suite=suite)
    missing = sorted(set(REQUIRED) - chosen.keys())
    (OUT / "missing.json").write_text(json.dumps({
        "required": missing, "optional": sorted(set(OPTIONAL) - chosen.keys())
    }, indent=2) + "\n")
    # Persist exact versions and authenticated hashes even if a later payload fails.
    manifest = {}
    for name, p in sorted(chosen.items()):
        manifest[name] = {k: p[k] for k in ("Version", "Architecture", "Filename",
                                            "SHA256", "Size", "mirror", "suite")}
    (OUT / "package-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    if missing:
        raise SystemExit("Missing required historical packages: " + ", ".join(missing))
    for name, p in sorted(manifest.items()):
        filename = pathlib.PurePosixPath(p["Filename"])
        if filename.is_absolute() or ".." in filename.parts or not str(filename).startswith("pool/"):
            raise ValueError("Invalid package path")
        deb = CACHE / filename.name
        get(p["mirror"] + "/" + str(filename), deb)
        check(deb, p["SHA256"], p["Size"])
        actual = subprocess.check_output(["dpkg-deb", "-f", str(deb), "Package"], text=True).strip()
        version = subprocess.check_output(["dpkg-deb", "-f", str(deb), "Version"], text=True).strip()
        if (actual, version) != (name, p["Version"]):
            raise ValueError("Package identity mismatch")
        dest = CACHE / name
        dest.mkdir()
        subprocess.run(["dpkg-deb", "-x", str(deb), str(dest)], check=True)
        report = OUT / "packages" / name
        report.mkdir(parents=True)
        inventory(dest, report)
        print("VERIFIED", name, version, p["SHA256"], flush=True)
    print("INVENTORY COMPLETE; no original desktop screenshot or effective VM settings established")

if __name__ == "__main__":
    main()
