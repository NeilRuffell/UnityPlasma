#!/usr/bin/env python3
"""Register only the owned experimental session, never modify Plasma service files."""
import os
import pathlib
import pwd
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path("/usr/local/share/unityplasma-experimental")
ENTRY = pathlib.Path("/usr/share/wayland-sessions/unityplasma-experimental.desktop")
ACCOUNT = "unityplasma-test"
MARKER = "UnityPlasma experimental registration v1\n"
STOCK = pathlib.Path("/usr/share/wayland-sessions/plasma.desktop")
HELPER = "/usr/lib/x86_64-linux-gnu/libexec/plasma-dbus-run-session-if-needed"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def owned():
    if ROOT.exists() or ROOT.is_symlink():
        require(ROOT.is_dir() and not ROOT.is_symlink() and ROOT.stat().st_uid == 0,
                "Refusing foreign installation directory")
        marker = ROOT / ".unityplasma-owned"
        require(marker.is_file() and not marker.is_symlink() and marker.read_text() == MARKER,
                "Refusing unrecognized installation")
        if ENTRY.exists() or ENTRY.is_symlink():
            require(ENTRY.is_file() and not ENTRY.is_symlink() and ENTRY.stat().st_uid == 0
                    and ENTRY.read_bytes() == (ROOT / "login-session.desktop").read_bytes(),
                    "Refusing foreign or changed login entry")
        return True
    require(not ENTRY.exists() and not ENTRY.is_symlink(), "Refusing orphaned login entry")
    return False


def require_logged_out():
    try:
        uid = pwd.getpwnam(ACCOUNT).pw_uid
    except KeyError:
        require(sys.argv[1] == "remove", "Dedicated test account does not exist")
        return
    require(uid >= 1000 and ACCOUNT != os.environ.get("SUDO_USER"),
            "Use a separate unprivileged test account")
    sessions = subprocess.check_output(["loginctl", "list-sessions", "--no-legend", "--no-pager"], text=True)
    require(not any(len(line.split()) >= 2 and line.split()[1] == str(uid)
                    for line in sessions.splitlines()), "Log the test account out completely before install/update/remove")


def main():
    require(os.geteuid() == 0, "Root registration only; use install-session.sh")
    require(len(sys.argv) in (2, 3), "Usage: register-session.py install PAYLOAD | remove")
    op = sys.argv[1]
    require(op in ("install", "remove") and len(sys.argv) == (3 if op == "install" else 2),
            "Invalid operation")
    require(op != "install", "Dedicated-account registration retired; see docs/same-account-session.md")
    require_logged_out()
    present = owned()
    if op == "remove":
        if present:
            if ENTRY.exists():
                ENTRY.unlink()
            shutil.rmtree(ROOT)
        print("Experimental registration removed; account and all user configuration preserved.")
        return
    require(STOCK.is_file() and
            ("Exec="+HELPER+" /usr/bin/startplasma-wayland") in STOCK.read_text().splitlines(),
            "Unexpected stock login entry; installation not qualified for this host")
    for binary in (HELPER, "/usr/bin/startplasma-wayland"):
        require(os.access(binary, os.X_OK), "Missing startup binary: "+binary)
    for package in ("plasma-workspace", "kwin-wayland"):
        version = subprocess.check_output(["dpkg-query", "-W", "-f=$"+"{Version}", package], text=True)
        require(version.startswith("4:6.7.5-"), "Unqualified installed version: "+package+" "+version)
    payload = pathlib.Path(sys.argv[2]).resolve(strict=True)
    require(payload.is_dir(), "Missing payload")
    for p in payload.rglob("*"):
        require(not p.is_symlink() and (p.is_file() or p.is_dir()), "Unexpected payload object")
    for p in ("start-session", "session-check.sh", "login-session.desktop", "revision",
              "data/plasma/shells/org.unityplasma.desktop/metadata.json",
              "data/plasma/plasmoids/org.unityplasma.panel/metadata.json",
              "data/plasma/plasmoids/org.unityplasma.launcher/metadata.json"):
        require((payload / p).is_file(), "Missing payload file: "+p)
    entry = (payload / "login-session.desktop").read_bytes()
    require(b"Exec="+HELPER.encode()+b" /usr/local/share/unityplasma-experimental/start-session\n" in entry,
            "Unexpected session command")
    ROOT.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".unityplasma-", dir=ROOT.parent) as tmp:
        new = pathlib.Path(tmp) / "new"
        backup = pathlib.Path(tmp) / "previous"
        shutil.copytree(payload, new)
        for p in [new, *new.rglob("*")]:
            p.chmod(0o755 if p.is_dir() else 0o644)
        for p in ("start-session", "session-check.sh"):
            (new / p).chmod(0o755)
        (new / ".unityplasma-owned").write_text(MARKER)
        fd, tempname = tempfile.mkstemp(prefix=".unityplasma-", dir=ENTRY.parent)
        try:
            with os.fdopen(fd, "wb") as out:
                out.write(entry)
                os.fchmod(out.fileno(), 0o644)
            if present:
                ROOT.rename(backup)
            try:
                new.rename(ROOT)
                os.replace(tempname, ENTRY)
            except BaseException:
                if ROOT.exists():
                    shutil.rmtree(ROOT)
                if backup.exists():
                    backup.rename(ROOT)
                raise
        finally:
            if os.path.exists(tempname):
                os.unlink(tempname)
    print("Registered", ENTRY)
    print("Revision", (ROOT/"revision").read_text().strip())
    print("Select UnityPlasma (Wayland, Experimental) at login as unityplasma-test.")


if __name__ == "__main__":
    main()
