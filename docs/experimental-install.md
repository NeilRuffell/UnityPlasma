# Experimental installation — current limits

The dedicated-account and Plasma-hosted experimental instructions are retired. The currently tested same-account standalone entry is separate from stock Plasma; see [same-account session](same-account-session.md).

Do not run the old installer for a fresh deployment. `tools/register-standalone.py` intentionally pins a particular historical revision and manifest SHA; it does not accept a generic fresh current-main stage. Fresh registration of the latest baseline requires a newly approved manifest/registration qualification before distribution. Existing installed UnityQt is updated via its guarded shell-only transaction on the active native session.

Source integration into main is not a system installation, stable release, or permission to reboot/logout. Recovery/unregistration procedures require the shell to be inactive and the route to be owned; see the same-account document. The following is historical, not runnable current deployment guidance.

---

## Historical record — superseded where inconsistent

The material below is preserved as dated evidence. Do not execute old commands or interpret old pending/pass statements as current status. See [current status](status.md).

# Experimental installation — retired dedicated-account candidate

**Historical record only. Do not run the installation instructions below.** Operator rejected a separate account; install registration is disabled pending the [same-account session](same-account-session.md). Legacy uninstall is retained.

The alternate shell gate passed on ed99acd7f3f6c23cfadcb702399176dadeb1816b, archive unityplasma-login-shell-Zp8lZm3r.zip (1306246 bytes, 374 entries, CRC clean, SHA256 3d516b883a5ae8b394406bebe3359c6cedd1869b3e73b0855b81c535167258a9). Outer/native/audit/config exit 0. 64 PNGs fully decoded. Read-only audit screen 0 panel 3 launcher 20; screen 1 panel 21 launcher 23. Independent saved appletsrc contains two Unity panels and launchers and no stock appletsrc in disposable config. KWin WL-0/WL-1 1366x768 logical at scale 1.5, docks top 24/left 64, frames 2049x36/96x1116; fixture on WL-0 only, screen filtering passed; QWindow DPR 1.5, QScreen 2. No new custom QML errors in log; existing portal and plugin warnings. Host stock Exec uses /usr/lib/x86_64-linux-gnu/libexec/plasma-dbus-run-session-if-needed /usr/bin/startplasma-wayland; ShellPackage override empty, existing user service drop-in 90-airclassic.conf. Never modify that override or existing desktop project's files.

## Install and test

From development account, with the dedicated account logged out:
```bash
cd ~/Projects/UnityPlasma/source && git pull --ff-only && (id unityplasma-test >/dev/null 2>&1 || sudo adduser unityplasma-test) && bash install-session.sh
```
This creates the test account only if absent (adduser prompts for password); installer builds and stages packages as ordinary user, then explicitly requests sudo for registration. It supports reinstall/update while the test account is logged out. Writes only the owned /usr/local/share/unityplasma-experimental tree and /usr/share/wayland-sessions/unityplasma-experimental.desktop. Does not change Plasma services, login manager configuration, default session, global KDE settings or existing account layout. Session selector is native PLASMA_DEFAULT_SHELL, with session-scoped XDG_DATA_DIRS; the KDE startup service lifecycle remains stock. Wrapper rejects other accounts, a ShellPackage override, non-stock service fragment/drop-ins, already running shell and stale selector environment. Installation is qualified only for the observed Kubuntu 6.7.5 package versions and entry. Normal Plasma remains selectable. Initial generated pinned art uses Breeze; dynamic icon-theme updates remain outstanding. No default wallpaper/font enforcement. Native session actions are real in this installed session, unlike nested qualification.

Save work, log out of your regular session, select UnityPlasma (Wayland, Experimental) on SDDM and log in as unityplasma-test. Use native System Settings / Super+P. In a terminal inside UnityPlasma:
```bash
bash /usr/local/share/unityplasma-experimental/session-check.sh
```
Upload install-session ZIP and physical ZIP after reviewing contents. Test login, displays, maximize/move windows, Super+P, gestures and normal logout; do not test shutdown/reboot/suspend as initial acceptance. No automatic physical screenshots or personal config collected. Read-only checker verifies running systemd shell selector, data path, output enumeration, panel structure and saved layout; it does not prove actual compositor geometry or input. Manual hotplug and mixed DPI remain unqualified; initially attach displays before logging in. If login fails, return to normal Plasma, or Ctrl+Alt+F3, log in as regular user and remove registration:
```bash
cd ~/Projects/UnityPlasma/source && sudo python3 tools/register-session.py remove
```
Uninstall retains all user data and the test account, refuses foreign installation paths, and requires test account logged out. No automatic account deletion. Native startup environment propagation, cleanup and real logout still require verification. If selector fails or ordinary Plasma appears, stop and report rather than manually replacing the running shell. No physical install success claimed until evidence.

This dedicated-account procedure remains historical. Current same-account registration uses install-session.sh and the new session routing design documented in same-account-session.md.
