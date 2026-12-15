#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p evidence sandbox
dir="$(mktemp -d "$PWD/evidence/xenial-reference-XXXXXXXX")"
cache="$(mktemp -d "$PWD/sandbox/xenial-reference-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    status=$?
    trap - EXIT
    printf '%s\n' "$status" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib, sys, zipfile
root = pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2], "x", compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file() and not p.is_symlink():
            z.write(p, p.relative_to(root))
PY
    printf '\nEvidence: %s\n' "$archive"
    exit "$status"
}
trap finish EXIT
{ git rev-parse HEAD; git status --short; date -Is; dpkg-query -W ubuntu-keyring gpgv dpkg; } > "$dir/environment.txt" 2>&1
printf '%s\n' "$cache" > "$dir/cache-location.txt"
printf 'Acquiring signed Xenial package metadata and original appearance packages. No installation.\n'
python3 tools/test-xenial-signature.py > "$dir/signature-policy-tests.log" 2>&1
python3 -u tools/inventory-xenial.py "$dir" "$cache" > "$dir/inventory.log" 2>&1
