#!/usr/bin/env python3
"""Replay the captured D-Bus reply and reject incomplete/invalid records."""
import pathlib
import runpy
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
parse = runpy.run_path(str(ROOT / "tools/check-login-layout.py"))["parse"]
reply = (ROOT / "tests/login-layout-audit-reply.txt").read_text()


class AuditTests(unittest.TestCase):
    def test_captured_reply(self):
        self.assertEqual(parse(reply), [
            {"screen": 0, "panel": 3, "launcher": 20},
            {"screen": 1, "panel": 21, "launcher": 23},
        ])

    def test_invalid_replies(self):
        for bad in ("('',)", reply.replace('"screen":1', '"screen":0'),
                    reply.replace('"launcher":23', '"launcher":3'),
                    reply.replace('"launcher":23', '"launcher":true'),
                    reply.replace('}', '}unexpected', 1),
                    reply.replace('"panel":3', '"panel":0')):
            with self.subTest(reply=bad):
                with self.assertRaises((ValueError, SyntaxError)):
                    parse(bad)


if __name__ == "__main__":
    unittest.main(verbosity=2)
