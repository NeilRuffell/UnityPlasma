#!/usr/bin/env python3
"""Synthetic and captured machine-status policy tests; not cryptographic verification."""
from pathlib import Path
import unittest
from xenial_signature import verified_signers

RSA = "790BC7277767219C42C86F933B4FE6ACC0B21F32"
RSA2018 = "F6ECB3762474EDA9D21B7022871920D1991BC93C"
LEGACY = "40976EAF437D05B5"

def status(*lines):
    return "".join("[GNUPG:] " + line + "\n" for line in lines)

def signed(fpr=RSA, algorithm="10"):
    return status("NEWSIG", "GOODSIG " + fpr[-16:] + " Ubuntu Archive",
                  "VALIDSIG " + fpr + " 2016-04-21 1461281026 0 4 0 1 "
                  + algorithm + " 01 " + fpr)

missing = status("NEWSIG", "ERRSIG " + LEGACY + " 17 2 01 1461281026 9",
                 "NO_PUBKEY " + LEGACY)

class SignaturePolicy(unittest.TestCase):
    def test_clean(self):
        self.assertEqual(verified_signers(0, signed()), [RSA])

    def test_2018(self):
        self.assertEqual(verified_signers(0, signed(RSA2018)), [RSA2018])

    def test_dual_rsa(self):
        self.assertEqual(verified_signers(0, signed() + signed(RSA2018)),
                         sorted([RSA, RSA2018]))

    def test_historical_missing_cosignature(self):
        self.assertEqual(verified_signers(2, missing + signed()), [RSA])

    def test_captured_xenial_status(self):
        transcript = (Path(__file__).resolve().parents[1] / "tests" /
                      "xenial-gpgv-status-2.4.9.txt").read_text()
        self.assertEqual(verified_signers(2, transcript), [RSA])
        with self.assertRaises(ValueError):
            verified_signers(2, transcript.replace("GOODSIG", "BADSIG"))

    def test_plaintext_not_authentication(self):
        marker = status("PLAINTEXT 74 0")
        self.assertEqual(verified_signers(0, marker + signed()), [RSA])
        for output in (marker, marker + missing, marker + marker + signed(),
                       signed() + marker, status("PLAINTEXT 62 0") + signed(),
                       status("PLAINTEXT 74 0 unexpected") + signed()):
            with self.subTest(output=output):
                with self.assertRaises(ValueError):
                    verified_signers(0, output)

    def test_rejections(self):
        for rc, output in (
            (2, missing), (2, signed()), (0, missing + signed()),
            (1, missing + signed()), (2, signed() + status("NO_PUBKEY " + LEGACY)),
            (2, signed() + missing + missing),
            (2, signed() + missing.replace(LEGACY, "AAAAAAAAAAAAAAAA")),
            (2, signed() + missing.replace(" 9\n", " 4\n")),
            (0, signed("A" * 40)), (0, signed(algorithm="2")),
            (0, signed().replace("GOODSIG", "BADSIG")),
            (0, signed() + status("EXPKEYSIG " + RSA[-16:])),
            (0, signed() + status("REVKEYSIG " + RSA[-16:])),
            (0, signed() + status("FAILURE gpg-exit 1")),
            (0, signed().replace("GOODSIG " + RSA[-16:], "GOODSIG AAAAAAAAAAAAAAAA")),
            (0, ""), (0, "Good signature\n"),
        ):
            with self.subTest(rc=rc, output=output):
                with self.assertRaises(ValueError):
                    verified_signers(rc, output)

if __name__ == "__main__":
    unittest.main(verbosity=2)
