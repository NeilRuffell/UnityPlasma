#!/usr/bin/env bash
# Read-only inventory of the actual installed KDE session integration.
set -euo pipefail
cd "$(dirname "$0")"
[[ $(id -u) != 0 ]] || { echo "Run as your normal user." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-login-preflight-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.iterdir()):
        if f.is_file() and not f.is_symlink(): z.write(f,f.name)
PY
    printf 'Evidence: %s\n' "$archive"
    exit "$rc"
}
trap finish EXIT
probe() {
    printf '\n### %s\n' "$*"
    local rc=0
    timeout 15 "$@" 2>&1 || rc=$?
    printf 'exit=%s\n' "$rc"
}
{
    git rev-parse HEAD
    git status --porcelain --untracked-files=no
    probe dpkg-query -W plasma-workspace kwin-wayland plasma-workspace-wayland sddm kscreen powerdevil plasma-nm polkit-kde-agent-1
    for k in XDG_SESSION_TYPE XDG_CURRENT_DESKTOP XDG_SESSION_DESKTOP DESKTOP_SESSION; do
        printf '%s=%s\n' "$k" "${!k-}"
    done
} > "$dir/environment.txt"
{
    probe systemctl --user list-unit-files 'plasma*' 'graphical-session*' 'xdg-desktop*' --no-pager
    probe systemctl --user list-units 'plasma*' 'graphical-session*' 'xdg-desktop*' --all --no-pager
    for u in plasma-workspace.target plasma-workspace-wayland.target plasma-core.target plasma-plasmashell.service plasma-kwin_wayland.service plasma-ksmserver.service plasma-ksplash.service plasma-kded6.service plasma-powerdevil.service plasma-polkit-agent.service graphical-session.target; do
        probe systemctl --user cat "$u"
        probe systemctl --user show "$u" -p LoadState -p ActiveState -p FragmentPath -p DropInPaths -p Requires -p Wants -p PartOf -p BindsTo -p Before -p After -p ExecStart -p Type -p BusName
    done
} > "$dir/units.log"
{
    for d in /usr/share/wayland-sessions /usr/local/share/wayland-sessions; do
        [[ -d "$d" ]] || continue
        for f in "$d"/*.desktop; do
            [[ -f "$f" ]] || continue
            printf '\n### %s\n' "$f"
            grep -E '^(Name|Exec|TryExec|DesktopNames|X-KDE-)' "$f" || :
        done
    done
    for c in startplasma-wayland kwin_wayland kwin_wayland_wrapper ksmserver kscreen-doctor kded6; do
        command -v "$c" || :
    done
    for f in /usr/local/share/unityplasma-experimental/start-session /usr/local/share/unityplasma-experimental/revision; do
        if [[ -f "$f" ]]; then sha256sum "$f"; fi
    done
} > "$dir/login.log"
{
    # Listing names and checking owners does not activate native services.
    probe busctl --user --no-pager list
    for n in org.kde.KWin org.kde.plasmashell org.kde.ksmserver org.kde.Shutdown org.kde.LogoutPrompt org.freedesktop.ScreenSaver org.kde.StatusNotifierWatcher com.canonical.AppMenu.Registrar; do
        printf '\n### %s\n' "$n"
        probe busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus NameHasOwner s "$n"
    done
    if [[ -n "${XDG_SESSION_ID-}" ]]; then
        probe loginctl show-session "$XDG_SESSION_ID" -p Type -p Class -p Desktop -p Service -p State -p Active
    fi
} > "$dir/services.log"
printf 'Read-only inventory complete; no session or service changes made.\n'
