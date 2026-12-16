# Agreed product scope — standalone UnityQt

Separate selectable same-account Wayland session on the native KDE/KWin stack. Native Qt/KDE application styles, fonts, icons, wallpaper preferences, window decorations and display configuration remain user/distro selected. The implementation is a standalone Qt shell, not a Plasma containment, widget, compositor fork or distribution theme recreation.

Native KDE services and APIs remain authoritative: KWin, display configuration, virtual desktop gestures, global shortcuts, tray/indicators and session actions. The shell owns its panel, launcher, Dash, HUD and wallpaper UI. Existing native Super launcher action is reused, Alt HUD uses native global shortcuts; no raw key listeners. Shell-only updates preserve app windows and the compositor.

Current physical baseline and open acceptance gates are in [status](status.md) and [roadmap](roadmap.md). Legacy Plasma-hosted and separate-account instructions below are historical only.

---

## Historical record — superseded where inconsistent

The material below is preserved as dated evidence. Do not execute old commands or interpret old pending/pass statements as current status. See [current status](status.md).

# Agreed product scope and experimental session

UnityPlasma is a modern native KDE implementation of the Unity 7 shell, using Ubuntu 16.04 Unity 7.4.5 as authoritative reference. It is not a recreation of Ubuntu's distro appearance or a KWin fork. Preserve the chosen Qt application style, color scheme, application icons, font preferences, wallpaper, cursor, decorations and native services. Ubuntu fonts can be initial defaults when installed, wallpaper optional. Unity-specific artwork, layout, menus, interactions and behavior remain fidelity targets.

Agreed next order: experimental selectable Wayland session and reversible registration; physical multi-monitor qualification; shared application-styled indicator menu infrastructure; individual indicators using native backend services; launcher/global menu; Dash/window spread/workspaces; visual refinement/performance; HUD last. Use shared logic for menu layout/position/focus/navigation and native application styling (investigate Qt Quick desktop style or QMenu integration), not a hard-coded Ambiance menu renderer. Third-party tray remains native. Native KWin/KDE display arrangement, Meta+P, touchpad gestures, hardware keys, lock and session management remain authoritative; physical verification pending. Panel per monitor, configurable launcher all/primary and task filtering; indicator placement policy configurable in future, currently tray first screen only. Do not imply options exist yet.

## Session candidate gate

KDE Plasma 6.7.5 source: libplasma src/plasma/packagestructure/shell/shellpackage.cpp defines layout.js and X-Plasma-FallbackPackage; plasma-workspace shell/shellcorona.cpp uses plasma-<shell>-appletsrc and PLASMA_DEFAULT_SHELL (unless ShellPackage configured), creates desktop outputs before loadDefaultLayout. The package inherits standard desktop QML through fallback, and owns only the initial Unity layout. No stock shell files copied or modified. Use the existing disposable two-output test and intercepted session adapter, with environment selection of org.unityplasma.desktop, no D-Bus panel creation/removal. Require layout audit and distinct persisted configuration plus existing compositor, screenshot and task assertions. No actual login registration yet. This gate does not test systemd-managed startup, shell selector propagation through startplasma, logout, monitor hotplug or physical devices. Next verify installed stock session entry, ShellPackage override and systemd environment cleanup, then register a reversible session with a separate layout. Prefer first physical test with a dedicated test user; stock KDE configuration/services are otherwise shared within the same account. No automatic logout, reboot, shell replacement or system-wide install in this step.

Prior typography preview at fb5ee6d: original archive is not available for independent verification in the current evidence review. Treat the previous pass claim as unverified; retain native font policy as intended scope.

Alternate shell gate passed at ed99acd7; see experimental-install.md for scoped experimental registration and physical test procedure. The earlier candidate-gate restrictions describe nested qualification, not the separately authorized experimental installer.

**Operator correction:** dedicated test account rejected. Direct login with existing user, in-session shell-only updates; see same-account-session.md. Supersedes earlier dedicated-account proposal.

Operator raised no-Plasma-panels/widgets requirement after first physical login. Current containments and stock applets are a baseline, not evidence of an independent shell. See physical-login-results.md for recommended standalone Qt surface investigation and unresolved desktop-host boundary.

**Confirmed architecture override:** standalone UnityQt, no plasmashell process, panel containments or stock widgets in final session. Native KWin/KDE services retained where appropriate. See standalone-architecture.md for migration gates. Prior alternate shell implementation is legacy evidence.
