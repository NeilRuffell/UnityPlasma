# Run only in the existing guarded disposable nested child. Sourced so
# shell_pid and the cleanup trap continue to own the current shell process.
[[ "${UNITY_RELOAD_GATE:-}" == 1 && "${UNITY_LOGIN_SHELL_GATE:-}" == 1 ]]
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
[[ -x "$PWD/build/menu-probe" && "$PLASMA_DEFAULT_SHELL" == org.unityplasma.desktop ]]
reload_dir="$UNITY_EVIDENCE/reload"
mkdir "$reload_dir"
owner() {
    timeout 8 gdbus call --session --dest org.freedesktop.DBus \
        --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.GetNameOwner "$1"
}
audit() {
    timeout 10 gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell \
        --method org.kde.PlasmaShell.evaluateScript "$(cat tests/login-layout-audit.js)" > "$reload_dir/$1-layout.log"
    python3 tools/check-login-layout.py "$reload_dir/$1-layout.log" > "$reload_dir/$1-layout.json"
}
window_snapshot() {
    local phase="$1" script_id script_name="unityplasma-reload-$1"
    # Read-only script; never targets a real host bus.
    timeout 8 gdbus call --session --dest org.kde.KWin --object-path /Scripting \
        --method org.kde.kwin.Scripting.loadScript "$(realpath tests/reload-window.js)" "$script_name" > "$reload_dir/$phase-script-load.log"
    script_id="$(python3 - "$reload_dir/$phase-script-load.log" <<'PY'
import pathlib,re,sys
m=re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*",pathlib.Path(sys.argv[1]).read_text())
if not m: raise SystemExit("Invalid script ID")
print(m.group(1))
PY
)"
    timeout 8 gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$script_id" \
        --method org.kde.kwin.Script.run > "$reload_dir/$phase-script-run.log"
    for ((i=0;i<8;i++)); do
        if python3 tools/check-reload.py snapshot "$UNITY_EVIDENCE/kwin.log" "$phase" "$fixture_pid" > "$reload_dir/$phase-window.json.tmp" 2> "$reload_dir/$phase-window-check.log"; then
            mv "$reload_dir/$phase-window.json.tmp" "$reload_dir/$phase-window.json"
            break
        fi
        sleep 1
    done
    timeout 8 gdbus call --session --dest org.kde.KWin --object-path /Scripting \
        --method org.kde.kwin.Scripting.unloadScript "$script_name" > "$reload_dir/$phase-script-unload.log" 2>&1
    [[ -s "$reload_dir/$phase-window.json" ]]
}

QT_QPA_PLATFORMTHEME=kde "$PWD/build/menu-probe" --preview > "$reload_dir/fixture.log" 2>&1 &
fixture_pid=$!
trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
for ((i=0;i<10;i++)); do
    grep -q 'menu fixture shown' "$reload_dir/fixture.log" && break
    kill -0 "$fixture_pid"
    sleep 1
done
grep -q 'menu fixture shown' "$reload_dir/fixture.log"
sleep 2
owner org.kde.KWin > "$reload_dir/before-kwin-owner.txt"
owner org.kde.plasmashell > "$reload_dir/before-shell-owner.txt"
printf '%s\n' "$shell_pid" > "$reload_dir/before-shell-pid.txt"
printf '%s\n' "$fixture_pid" > "$reload_dir/fixture-pid.txt"
audit before
window_snapshot before
# Signal only the shell child started by this private nested test.
# Wait for graceful config sync before starting a new instance.
kill -TERM "$shell_pid"
wait "$shell_pid"
kill -0 "$fixture_pid"
owner org.kde.KWin > "$reload_dir/during-kwin-owner.txt"
cmp "$reload_dir/before-kwin-owner.txt" "$reload_dir/during-kwin-owner.txt"
# Remove only disposable stale capture files. Require fresh captures from
# the new shell. No configuration files or app processes are touched.
rm -f "$UNITY_STAGE/contents/ui/native-panel.png" "$UNITY_LAUNCHER_STAGE/contents/ui/native-launcher.png"
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then
    grep -q '^UNITY_CONFIG_NAMESPACE_INITIALIZED$' "$UNITY_EVIDENCE/plasmashell.log"
    cp "$XDG_CONFIG_HOME/plasmashellrc" "$UNITY_EVIDENCE/namespace/stock-first-exit.ini"
    if [[ -f "$XDG_CONFIG_HOME/unityplasma-shellrc" ]]; then
        cp "$XDG_CONFIG_HOME/unityplasma-shellrc" "$UNITY_EVIDENCE/namespace/unity-first-exit.ini"
    fi
    cmp "$UNITY_EVIDENCE/namespace/stock-first-exit.ini" "$UNITY_EVIDENCE/namespace/stock-before.ini"
    python3 - "$UNITY_LAUNCHER_STAGE/contents/ui/main.qml" <<'PY'
import pathlib,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
needle="    // Dash qualification hook"
assert s.count(needle)==1
p.write_text(s.replace(needle,pathlib.Path("tests/config-launch-hook.qml.txt").read_text()))
PY
    "${shell_command[@]}" > "$reload_dir/restarted-plasmashell.log" 2>&1 &
else
    plasmashell --no-respawn --shell-plugin org.unityplasma.desktop > "$reload_dir/restarted-plasmashell.log" 2>&1 &
fi
shell_pid=$!
printf '%s\n' "$shell_pid" > "$reload_dir/after-shell-pid.txt"
for ((i=0;i<20;i++)); do
    if owner org.kde.plasmashell > "$reload_dir/after-shell-owner.txt" 2>/dev/null &&
       [[ -s "$UNITY_STAGE/contents/ui/native-panel.png" && -s "$UNITY_LAUNCHER_STAGE/contents/ui/native-launcher.png" ]]; then
        break
    fi
    kill -0 "$shell_pid"
    kill -0 "$fixture_pid"
    sleep 1
done
[[ -s "$UNITY_STAGE/contents/ui/native-panel.png" && -s "$UNITY_LAUNCHER_STAGE/contents/ui/native-launcher.png" ]]
grep -q 'UNITY_NATIVE_CAPTURE true' "$reload_dir/restarted-plasmashell.log"
grep -q 'UNITY_LAUNCHER_CAPTURE true' "$reload_dir/restarted-plasmashell.log"
cp "$UNITY_STAGE/contents/ui/native-panel.png" "$reload_dir/restarted-panel.png"
cp "$UNITY_LAUNCHER_STAGE/contents/ui/native-launcher.png" "$reload_dir/restarted-launcher.png"
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then
    grep -q '^UNITY_CONFIG_NAMESPACE_INITIALIZED$' "$reload_dir/restarted-plasmashell.log"
    for ((i=0;i<15;i++)); do
        [[ ! -s "$UNITY_EVIDENCE/namespace/launched-environment.json" ]] || break
        kill -0 "$shell_pid"
        sleep 1
    done
    [[ -s "$UNITY_EVIDENCE/namespace/launched-environment.json" ]]
    grep -q 'UNITY_CONFIG_FIXTURE_DISPATCH true' "$reload_dir/restarted-plasmashell.log"
fi
audit after
owner org.kde.KWin > "$reload_dir/after-kwin-owner.txt"
window_snapshot after
kill -0 "$fixture_pid"
python3 tools/check-reload.py verify "$reload_dir" > "$reload_dir/check.log"
if grep -E 'org\.unityplasma\.(panel|launcher)/.*(TypeError|ReferenceError|Binding loop|module .* is not installed|Type .* unavailable)' "$reload_dir/restarted-plasmashell.log"; then exit 1; fi
kill "$fixture_pid"
wait "$fixture_pid" || true
trap 'kill "$shell_pid" 2>/dev/null || true; wait "$shell_pid" 2>/dev/null || true' EXIT
printf '0\n' > "$reload_dir/exit-status.txt"
