#!/usr/bin/env python3
"""Disposable regression for the physical copy evidence checker."""
from pathlib import Path
import subprocess
import tempfile
import threading

checker = Path(__file__).with_name("check-desktop-copy.py").resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    desktop = root / "desktop"
    desktop.mkdir()
    sample = desktop / "UQ-copy-test.txt"
    baseline = root / "baseline"
    marker = "unique fixture"
    payload = (marker + "\n").encode()
    sample.write_bytes(payload)
    existing = desktop / "preexisting.txt"
    existing.write_bytes(payload)

    def run(*args, expected=0):
        result = subprocess.run(
            ["python3", str(checker), str(sample), str(baseline), marker, *args],
            capture_output=True, text=True)
        assert result.returncode == expected, (result.returncode, result.stdout, result.stderr)
        return result.stdout

    run("--snapshot")
    (desktop / "foreign-name.txt").write_bytes(payload)
    (desktop / "wrong.txt").write_bytes(b"wrong")
    (desktop / "linked.txt").symlink_to(sample)
    assert "matching copies: 1" in run("--wait", "0", expected=1)
    timer = threading.Timer(0.3, lambda: (desktop / "another name.txt").write_bytes(payload))
    timer.start()
    try:
        assert "matching copies: 2" in run("--wait", "2")
    finally:
        timer.join()
    (desktop / "extra.txt").write_bytes(payload)
    assert "matching copies: 3" in run("--wait", "0")
    sample.write_bytes(b"bad")
    assert "original payload missing" in run("--wait", "0", expected=2)
    assert existing.read_bytes() == payload

print("PASS: baseline, payload, symlink, alternate names, delayed/extra copies, incomplete observation, original preservation")
