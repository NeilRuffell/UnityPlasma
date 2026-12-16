#!/usr/bin/env python3
"""Observe disposable desktop copies without relying on their chosen names."""
import argparse
import json
import os
from pathlib import Path
import stat
import time


def matches(path, expected):
    # Read only regular files, never follow symlinks or block on a FIFO.
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
        with os.fdopen(fd, "rb") as handle:
            info = os.fstat(handle.fileno())
            return (stat.S_ISREG(info.st_mode) and info.st_size == len(expected)
                    and handle.read(len(expected) + 1) == expected)
    except OSError:
        return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sample", type=Path)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("marker")
    parser.add_argument("--snapshot", action="store_true")
    parser.add_argument("--wait", type=float, default=5)
    args = parser.parse_args()
    if args.snapshot:
        # Private temporary file, never included in the evidence archive.
        args.baseline.write_text(json.dumps([p.name for p in args.sample.parent.iterdir()]))
        return 0
    baseline = set(json.loads(args.baseline.read_text()))
    expected = (args.marker + "\n").encode()
    deadline = time.monotonic() + args.wait
    while True:
        original_ok = matches(args.sample, expected)
        copies = sorted(p.name for p in args.sample.parent.iterdir()
                        if p.name not in baseline and p != args.sample
                        and matches(p, expected))
        if (original_ok and len(copies) >= 2) or time.monotonic() >= deadline:
            break
        time.sleep(0.2)
    print("original intact:", original_ok)
    for name in copies:
        print(repr(name), True)
    print("matching copies:", len(copies))
    if not original_ok:
        print("FAIL: original payload missing or changed")
        return 2
    if len(copies) < 2:
        print("INCONCLUSIVE: fewer than two new exact-payload copies observed")
        return 1
    print("PASS: original and at least two new exact-payload copies observed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
