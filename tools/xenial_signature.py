"""Strict verification of GnuPG machine-readable historical archive signatures."""
# Official Ubuntu Archive Automatic Signing Keys (2012 and 2018).
ARCHIVE_FINGERPRINTS = frozenset((
    "790BC7277767219C42C86F933B4FE6ACC0B21F32",
    "F6ECB3762474EDA9D21B7022871920D1991BC93C",
))
LEGACY_KEY = "40976EAF437D05B5"

def verified_signers(returncode, status):
    """Only accept trusted RSA signatures and the exact missing legacy co-signature.

    GPGv performs cryptographic verification using the installed Ubuntu keyring.
    This parser does not authenticate bytes itself. Do not parse localized stderr.
    """
    valid, good, missing, errors = [], [], [], []
    for number, line in enumerate(status.splitlines()):
        if not line.startswith("[GNUPG:] "):
            raise ValueError("Unexpected GPG status output")
        fields = line[9:].split()
        if not fields:
            raise ValueError("Empty GPG status")
        tag, args = fields[0], fields[1:]
        if tag == "PLAINTEXT":
            # GPGv 2.4.9 emits this clear-signed text packet marker before
            # signature processing. It is not evidence of authentication.
            if number != 0 or args != ["74", "0"]:
                raise ValueError("Unexpected plaintext packet marker")
            continue
        if tag == "VALIDSIG":
            # Fingerprint, date, timestamp, expiry, version, reserved,
            # public-key algorithm, hash algorithm, signature class, primary fingerprint.
            if (len(args) < 10 or args[0] not in ARCHIVE_FINGERPRINTS
                    or args[9] != args[0] or args[6] != "1"
                    or args[7] not in ("8", "9", "10", "11")):
                raise ValueError("Unexpected archive signer or signature algorithm")
            valid.append(args[0])
        elif tag == "GOODSIG":
            if not args:
                raise ValueError("Missing GOODSIG identity")
            good.append(args[0])
        elif tag == "ERRSIG":
            if len(args) < 6 or args[0] != LEGACY_KEY or args[5] != "9":
                raise ValueError("Unacceptable signature error")
            errors.append(args[0])
        elif tag == "NO_PUBKEY":
            if args != [LEGACY_KEY]:
                raise ValueError("Unexpected missing key")
            missing.append(args[0])
        elif tag in ("NEWSIG", "KEY_CONSIDERED", "SIG_ID"):
            continue
        else:
            # Fail closed on bad, expired, revoked, malformed or unexpected statuses.
            raise ValueError("Unexpected GPG signature status: " + tag)
    if not valid or sorted(good) != sorted(fpr[-16:] for fpr in valid):
        raise ValueError("No matching trusted GOODSIG/VALIDSIG")
    if returncode == 0 and not errors and not missing:
        return sorted(set(valid))
    if returncode == 2 and errors == missing == [LEGACY_KEY]:
        return sorted(set(valid))
    raise ValueError("Unexpected GPG exit status or missing-key sequence")
