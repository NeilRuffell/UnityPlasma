#!/usr/bin/env python3
"""Validate the read-only Plasma D-Bus layout audit, not optional debug logs."""
import ast
import json
import pathlib
import sys

MARKER = "UNITY_LOGIN_LAYOUT_AUDIT "


def parse(text):
    reply = ast.literal_eval(text.strip())
    if not isinstance(reply, tuple) or len(reply) != 1 or not isinstance(reply[0], str):
        raise ValueError("Expected one D-Bus string result")
    remaining = reply[0].strip()
    records = []
    while remaining:
        if not remaining.startswith(MARKER):
            raise ValueError("Unexpected audit result: " + remaining)
        record, end = json.JSONDecoder().raw_decode(remaining[len(MARKER):])
        if not isinstance(record, dict) or set(record) != {"screen", "panel", "launcher"}:
            raise ValueError("Invalid audit record")
        if any(type(v) is not int or v < 0 for v in record.values()):
            raise ValueError("Invalid screen or containment ID")
        records.append(record)
        remaining = remaining[len(MARKER) + end:].strip()
    if len(records) != 2 or {r["screen"] for r in records} != {0, 1}:
        raise ValueError("Expected exactly one record for each of two screens")
    ids = [r[k] for r in records for k in ("panel", "launcher")]
    if len(set(ids)) != 4 or min(ids) <= 0:
        raise ValueError("Containments must have distinct positive IDs")
    return sorted(records, key=lambda r: r["screen"])


if __name__ == "__main__":
    print(json.dumps(parse(pathlib.Path(sys.argv[1]).read_text()), indent=2))
