#!/usr/bin/env bash
# Physical check of the panel application name resolver, a port of Plasma
# 6.7.5 libtaskmanager's window resolver (standalone/application-identity.*;
# docs/persistent-global-menu.md).
# Run inside a UnityQt login after `bash update-standalone.sh` at this
# revision. No input is injected and nothing is installed or restarted.
# Evidence: host fixtures (resolver; panel layout at five scales), the
# shell's UNITYQT_APP_IDENTITY journal lines, and for each of those windows
# the installed Plasma libtaskmanager's own result next to the shell's
# (identity-parity-probe, run with the shell's environment), two delayed
# captures and operator answers.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
root=/usr/local/share/unityqt-standalone
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-app-name-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(pathlib.Path(sys.argv[1]).iterdir()):
        if p.is_file(): z.write(p,p.name)
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
prior=$(ls -t "$HOME"/unityplasma-standalone-live-update-*.zip 2>/dev/null | head -n 1 || :)
[[ -n "$prior" ]] && cp "$prior" "$dir/prior-${prior##*/}"
{
    echo "source $(git rev-parse HEAD)"; git status --porcelain --untracked-files=no
    echo "installed $(cat "$root/revision" 2>&1)"
    dpkg-query -W qt6-base-dev libkf6service6 kwin-wayland 2>&1 || :
    echo "== XDG_DATA_DIRS $XDG_DATA_DIRS"
    echo "== LANGUAGE ${LANGUAGE:-} LANG ${LANG:-}"
} > "$dir/environment.txt"
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "Installed shell is not this revision; run bash update-standalone.sh first. See environment.txt." | tee "$dir/result.txt"
    exit 1
fi
inv=$(systemctl --user show "$unit" -p InvocationID --value)
# Fixtures on the host Qt/KService (evidence level: fixture).
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target application-identity-test identity-parity-probe panel-menu-layout-test -j2 > "$dir/fixture-build.log" 2>&1
fixture_rc=0
build/standalone/application-identity-test > "$dir/fixture-identity.log" 2>&1 || fixture_rc=1
mkdir -p sandbox
stage=$(mktemp -d "$PWD/sandbox/app-name-fixture-XXXXXXXX")
python3 tools/stage-panel.py "$stage/panel" > "$dir/fixture-stage.log" 2>&1
python3 tools/stage-window-art.py "$stage/panel" "$stage/window-art" >> "$dir/fixture-stage.log" 2>&1
cp standalone/StandalonePanel.qml "$stage/panel/contents/ui/"
for scale in 1 1.25 1.5 1.75 2; do
    env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale build/standalone/panel-menu-layout-test "$stage/panel/contents/ui" \
        > "$dir/fixture-layout-$scale.log" 2>&1 || fixture_rc=1
done
rm -rf "$stage"
grep -H '^RESULT' "$dir"/fixture-*.log | sed "s|$dir/||" | tee "$dir/fixture-summary.txt"
(( fixture_rc == 0 )) || { echo "Fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }
# Spectacle waits 4 s so the application window, not this terminal, is active.
capture() {
    printf '\n%s\n' "$2"
    read -r -p 'Press Enter, then click that window within 4 seconds: ' _
    if command -v spectacle >/dev/null; then
        spectacle -b -n -f -d 4000 -o "$dir/screen-$1.png" > "$dir/spectacle-$1.log" 2>&1 \
            || echo "capture failed" >> "$dir/spectacle-$1.log"
    else
        echo "spectacle not installed; no capture" > "$dir/spectacle-$1.log"
    fi
    sleep 1
}
capture chromium "1/2 Open Chromium (any way you like) in a normal, not maximized, window."
capture other "2/2 Open any other application (for example Dolphin or Kate), not maximized."
# Every window identity the shell resolved in this login, re-resolved by the
# installed Plasma libtaskmanager and by the shell's port, with the shell
# process's own environment (same XDG data directories and KSycoca).
journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" | grep 'UNITYQT_APP_IDENTITY' > "$dir/identity.log" || :
shell_pid=$(systemctl --user show "$unit" -p MainPID --value)
parity_rc=0
python3 - "$dir/identity.log" "$dir/identity-parity.jsonl" "$shell_pid" "$PWD/build/standalone/identity-parity-probe" <<'PY' || parity_rc=$?
import json,pathlib,re,subprocess,sys
log,out,shell,probe=sys.argv[1:]
env=dict(kv.split("=",1) for kv in pathlib.Path(f"/proc/{shell}/environ").read_bytes().decode(errors="replace").split("\0") if "=" in kv)
env["QT_QPA_PLATFORM"]="offscreen"
seen=set(); rows=[]
for line in pathlib.Path(log).read_text().splitlines():
    m=re.search(r"UNITYQT_APP_IDENTITY (\S*) (\d+) -> ",line)
    if not m or m.groups() in seen: continue
    seen.add(m.groups())
    if not pathlib.Path(f"/proc/{m.group(2)}").exists():
        rows.append(json.dumps({"appId":m.group(1),"pid":int(m.group(2)),"gone":True})); continue
    r=subprocess.run([probe,m.group(1),m.group(2)],env=env,capture_output=True,text=True,timeout=60)
    rows.append((r.stdout.strip().splitlines() or [json.dumps({"appId":m.group(1),"error":r.stderr[-400:]})])[-1])
pathlib.Path(out).write_text("\n".join(rows)+"\n")
live=[json.loads(r) for r in rows if '"gone"' not in r]
bad=[r.get("appId") for r in live if r.get("parity") is not True]
print("identity parity with Plasma libtaskmanager:",len(live)-len(bad),"/",len(live),"windows;", "mismatch: "+", ".join(bad) if bad else "all match")
sys.exit(1 if bad or not live else 0)
PY
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
answers=(
  "chromium|Does the panel show Chromium's own name (for example \"Chromium\") instead of chromium-browser?"
  "other|Does the other application show its normal name (not a document title or technical ID)?"
  "layout|Are the menus, window buttons, fonts and spacing otherwise unchanged?"
)
args=()
for entry in "${answers[@]}"; do args+=("${entry%%|*}" "$(ask "${entry#*|}")"); done
python3 - "$dir/operator.json" "${args[@]}" <<'PY'
import json,sys
v=sys.argv[2:]
json.dump(dict(zip(v[0::2],v[1::2])),open(sys.argv[1],"w"),indent=2)
PY
# Free-text answers such as "yes perfect": the first word decides.
if python3 - "$dir/operator.json" <<'PY'
import json,sys
a=json.load(open(sys.argv[1]))
bad=[k for k,v in a.items() if (v.strip().split() or [""])[0].lower().strip(".,!") not in ("yes","y")]
print("operator problems:",", ".join(bad) if bad else "none")
sys.exit(1 if bad else 0)
PY
then
    if (( parity_rc == 0 )); then echo "PASS fixtures, Plasma parity and operator answers" | tee "$dir/result.txt"
    else echo "FAIL Plasma parity; see identity-parity.jsonl" | tee "$dir/result.txt"; exit 1; fi
else echo "FAIL operator reported a problem; see operator.json and identity-parity.jsonl" | tee "$dir/result.txt"; exit 1
fi
