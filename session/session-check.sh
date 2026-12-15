#!/usr/bin/env bash
set -euo pipefail
root=/usr/local/share/unityplasma-experimental
[[ "${XDG_SESSION_TYPE:-}" == wayland ]] || { echo "Run inside UnityPlasma Wayland." >&2; exit 1; }
dir="$(mktemp -d "$HOME/unityplasma-physical-XXXXXXXX")"
archive="$dir.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.iterdir()):
        if f.is_file(): z.write(f,f.name)
PY
    printf 'Evidence: %s\n' "$archive"
    exit "$rc"
}
trap finish EXIT
cp "$root/revision" "$dir/revision.txt"
dpkg-query -W plasma-workspace kwin-wayland > "$dir/versions.txt"
kscreen-doctor -o > "$dir/outputs.txt" 2>&1
"$root/start-session" --check-active > "$dir/shell-pid.txt"
# Compare only hashes and booleans, never export personal settings.
python3 - "$dir" <<'PY'
import hashlib,json,os,pathlib,sys
state=pathlib.Path(os.environ["XDG_RUNTIME_DIR"])/"unityplasma-experimental/route.json"
config=pathlib.Path(os.environ.get("XDG_CONFIG_HOME") or pathlib.Path.home()/".config")
original=json.loads(state.read_text())["stock_hashes"]
results={}
for name,before in original.items():
    p=config/name
    after=hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else None
    results[name]=before==after
pathlib.Path(sys.argv[1],"stock-config-preserved.json").write_text(json.dumps(results,indent=2)+"\n")
assert all(results.values()), results
PY
timeout 15 gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell \
    --method org.kde.PlasmaShell.evaluateScript '
var p=panels();
for(var i=0;i<screenCount;++i) print("UNITY_PHYSICAL_SCREEN "+JSON.stringify({screen:i,geometry:screenGeometry(i)}));
for(var j=0;j<p.length;++j) print("UNITY_PHYSICAL_PANEL "+JSON.stringify({screen:p[j].screen,type:p[j].type,height:p[j].height,location:p[j].location,id:p[j].id}));
' > "$dir/panels.txt" 2>&1
python3 - "$dir/panels.txt" > "$dir/panel-check.txt" <<'PY'
import ast,json,pathlib,sys
s=ast.literal_eval(pathlib.Path(sys.argv[1]).read_text().strip())[0]
decoder=json.JSONDecoder()
rows=[]
while s.strip():
    kind,s=s.strip().split(" ",1)
    assert kind in ("UNITY_PHYSICAL_SCREEN","UNITY_PHYSICAL_PANEL"),kind
    row,end=decoder.raw_decode(s)
    rows.append((kind,row))
    s=s[end:]
screens=[r["screen"] for k,r in rows if k=="UNITY_PHYSICAL_SCREEN"]
panels=[r for k,r in rows if k=="UNITY_PHYSICAL_PANEL"]
assert screens and len(set(screens))==len(screens)
assert len(panels)==2*len(screens),panels
for screen in screens:
    actual=sorted((p["type"],p["height"],p["location"]) for p in panels if p["screen"]==screen)
    assert actual==[("org.unityplasma.launcher",64,"left"),("org.unityplasma.panel",24,"top")],actual
print("Physical shell layout audit passed for",len(screens),"screens")
PY
config="${XDG_CONFIG_HOME:-$HOME/.config}/plasma-org.unityplasma.desktop-appletsrc"
[[ -s "$config" ]]
[[ -s "${XDG_CONFIG_HOME:-$HOME/.config}/unityplasma-shellrc" ]]
printf 'Separate UnityPlasma layout and main configuration exist.\n' > "$dir/config-check.txt"
printf 'Read-only session check passed. Verify Super+P, display settings, touchpad and window movement manually; no power actions tested.\n'
