#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p evidence reference/cache
dir="$(mktemp -d "$PWD/evidence/theme-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    status=$?
    trap - EXIT
    printf '%s\n' "$status" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
root=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file(): z.write(p,p.relative_to(root))
PY
    printf '\nEvidence: %s\n' "$archive" >&3
    exit "$status"
}
trap finish EXIT
exec 3>&1
exec > "$dir/run.log" 2>&1
git rev-parse HEAD
git status --short
pkg-config --modversion gtk+-3.0
fc-match -f "%{family} | %{style} | %{file}\\n" "Ubuntu:style=Bold"
fc-match -f "%{file}\\n" "Ubuntu:style=Bold" | head -n1 | xargs -r -d "\\n" sha256sum
pkg=light-themes_14.04+16.04.20160415-0ubuntu1_all.deb
url="https://archive.ubuntu.com/ubuntu/pool/main/u/ubuntu-themes/$pkg"
python3 - "$url" "$PWD/reference/cache/$pkg" <<'PY'
import pathlib,sys,urllib.request
p=pathlib.Path(sys.argv[2])
if not p.exists():
    with urllib.request.urlopen(sys.argv[1],timeout=60) as r:
        content=r.read()
    temp=p.with_suffix(".partial")
    temp.write_bytes(content)
    temp.replace(p)
PY
printf '%s\n' "$url"
printf '%s  %s\n' '2da7394bdf41800004feb9d452d2a8370d98def7d279187188e12655e43f8887' "reference/cache/$pkg" | sha256sum -c -
sha256sum "reference/cache/$pkg"
dpkg-deb -f "reference/cache/$pkg" Package Version
work="$(mktemp -d "$PWD/reference/cache/theme-XXXXXXXX")"
dpkg-deb -x "reference/cache/$pkg" "$work"
theme="$work/usr/share/themes/Ambiance/gtk-3.0"
[[ -f "$theme/gtk.css" ]]
# Include historical theme CSS and images, not the operator's personal config.
python3 tools/extract-panel-css.py "$theme" "$dir/panel-reference.css"
cc -Wall -Wextra tests/gtk-panel-reference.c -o "$work/probe" $(pkg-config --cflags --libs gtk+-3.0)
mkdir -p "$work/config" "$work/data" "$work/cache"
env -u GTK_THEME -u GTK_PATH -u GTK_MODULES \
    XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache" \
    "$work/probe" "$dir/panel-reference.css" "$dir"
bash build.sh > "$dir/build.log" 2>&1
cp build/panel-package/contents/ui/generated/manifest.json "$dir/strip-manifest.json"
result=0
for mode in baseline fractional-x; do
    for id in desktop files settings inactive; do
        active=1
        case "$id" in
            desktop) title="Ubuntu Desktop";;
            files) title="Files";;
            settings) title="System Settings";;
            inactive) title="Ubuntu Desktop"; active=0;;
        esac
        out="$dir/$mode/$id"
        mkdir -p "$out"
        for pair in 1:24 1.25:30 1.5:36 1.75:42 2:48; do
            scale="${pair%:*}"
            h="${pair#*:}"
            env -u QT_SCREEN_SCALE_FACTORS -u QT_DEVICE_PIXEL_RATIO \
                UNITY_TYPOGRAPHY_MODE="$mode" UNITY_TEST_TITLE="$title" UNITY_TEST_ACTIVE="$active" \
                QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR="$scale" \
                QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough \
                timeout 20 ./build/panel-probe "$out/panel-$scale.png" "$dir/gtk-strip-$h.png" "$out/diff-$scale.png" "$dir/gtk-title-$id-$h.png" "$out/title-diff-$scale.png" \
                > "$out/panel-$scale.log" 2>&1 || result=1
        done
    done
done
# Requalify the current shared artwork and selected title in the actual containment.
# This invokes a fresh isolated session, not the operator's primary plasmashell.
bash qualify-native.sh "$dir/native" > "$dir/native-run.log" 2>&1 || result=1
exit "$result"
