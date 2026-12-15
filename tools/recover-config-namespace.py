#!/usr/bin/env python3
"""Recover the exact disposable config files from an existing namespace run.
No shell launch, build, host config access or modifications."""
import difflib
import os
import shutil
import subprocess
import datetime
import hashlib
import pathlib
import re
import sys
import tempfile
import zipfile

root = pathlib.Path(__file__).resolve().parents[1]
if len(sys.argv) != 2 or not re.fullmatch(r"config-namespace-[A-Za-z0-9]{8}", sys.argv[1]):
    raise SystemExit("Usage: python3 tools/recover-config-namespace.py config-namespace-XXXXXXXX")
run = root / "evidence" / sys.argv[1] / "native"
log = (run / "stage-panel.log").read_text()
match = re.fullmatch(r"Staged 192 physical-height strips at (.+)/data/plasma/plasmoids/org\.unityplasma\.panel\s*", log)
if not match:
    raise SystemExit("Unrecognized stage log")
sandbox_root = (root / "sandbox").resolve(strict=True)
sandbox = pathlib.Path(match.group(1)).resolve(strict=True)
if sandbox.parent != sandbox_root or not re.fullmatch(r"native-[A-Za-z0-9]{8}", sandbox.name):
    raise SystemExit("Refusing non-disposable configuration path")
config = sandbox / "config"
if config.is_symlink() or not config.is_dir():
    raise SystemExit("Missing disposable configuration directory")
before = (run / "namespace/stock-before.ini").read_bytes()
if b"value=stock-settings-must-not-change" not in before:
    raise SystemExit("Missing expected sentinel")
if (run / "exit-status.txt").read_text().strip() != "1":
    raise SystemExit("Expected failed namespace run")
files = {"stock-before.ini": before, "source-revision.txt": (run / "environment.txt").read_bytes()}
for name in ("plasmashellrc", "unityplasma-shellrc"):
    p = config / name
    if p.is_file() and not p.is_symlink() and p.resolve().parent == config.resolve():
        files[name] = p.read_bytes()
    else:
        files[name+".missing.txt"] = b"Not present in disposable directory\n"
if "plasmashellrc" not in files:
    raise SystemExit("Missing disposable stock configuration")
files["stock-diff.txt"] = "".join(difflib.unified_diff(
    before.decode(errors="replace").splitlines(keepends=True),
    files["plasmashellrc"].decode(errors="replace").splitlines(keepends=True),
    fromfile="stock-before", tofile="stock-after")).encode()
# Only the exact failed disposable shell, not the live shell or all journal entries.
child_status = run / "child-exit-status.txt"
pid_file = run / "reload/after-shell-pid.txt"
if child_status.is_file() and child_status.read_text().strip() == "139" and pid_file.is_file():
    pid = pid_file.read_text().strip()
    if not re.fullmatch(r"[1-9][0-9]*", pid):
        raise SystemExit("Invalid failed child PID")
    crash_log = (run / "reload/restarted-plasmashell.log").read_text(errors="replace")
    if "UNITY_CONFIG_NAMESPACE_INITIALIZED" not in crash_log or "KCrash: Application 'plasmashell' crashing" not in crash_log:
        raise SystemExit("Expected nested crash markers missing")
    # Narrow the journal query by process ID, executable, UID and run time.
    # Never export the core, environment, memory, locals or full journal.
    start = pid_file.stat().st_mtime - 5
    end = child_status.stat().st_mtime + 15
    def stamp(value):
        return datetime.datetime.fromtimestamp(value).strftime("%Y-%m-%d %H:%M:%S")
    if shutil.which("coredumpctl"):
        cmd = ["coredumpctl", "--no-pager", "--since="+stamp(start), "--until="+stamp(end),
               "info", "COREDUMP_PID="+pid, "COREDUMP_EXE=/usr/bin/plasmashell",
               "COREDUMP_UID="+str(os.getuid())]
        try:
            result = subprocess.run(cmd, capture_output=True, text=True, errors="replace", timeout=20)
            # Only retain stack frames and thread headings, not metadata or memory.
            lines = [line.strip() for line in result.stdout.splitlines()
                     if re.match(r"\s*(?:Stack trace of thread \d+:|#\d+\s)", line)]
            files["crash-stack.txt"] = ("\n".join(lines)+"\n").encode()
            files["crash-lookup-status.txt"] = (
                f"PID={pid}\nexit={result.returncode}\nframes={sum(line.startswith('#') for line in lines)}\n"
            ).encode()
        except subprocess.TimeoutExpired:
            files["crash-lookup-status.txt"] = b"Crash lookup timed out\n"
    else:
        files["crash-lookup-status.txt"] = b"coredumpctl not installed\n"
    for name in ("stock-first-exit.ini", "unity-first-exit.ini", "launched-environment.json"):
        p = run / "namespace" / name
        if p.is_file() and not p.is_symlink():
            files[name] = p.read_bytes()
    files["final-stock-comparison.txt"] = (
        "Byte-identical after crash: "+str(files["plasmashellrc"] == before)+"\n"
    ).encode()
files["sha256.txt"] = "".join(hashlib.sha256(data).hexdigest()+"  "+name+"\n"
    for name,data in sorted(files.items())).encode()
with tempfile.NamedTemporaryFile(prefix="unityplasma-namespace-diagnostic-", suffix=".zip",
                                 dir=pathlib.Path.home(), delete=False) as temp:
    archive = pathlib.Path(temp.name)
with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as z:
    for name,data in sorted(files.items()):
        z.writestr(name,data)
print(files["stock-diff.txt"].decode(errors="replace"))
print("Evidence:", archive)
