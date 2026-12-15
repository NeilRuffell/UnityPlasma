# First same-account physical login — 4b0c1ff

Operator reported successful direct UnityPlasma login with existing account. Archive unityplasma-physical-TDzo0W3f.zip, 2366 bytes, SHA256 d12eaa4adbdc8b895f2fd0b15c7b3ec6dd0b5cc3ad0ebec880d5c0c4e6e1b1f8, 9 members, CRC clean, exit 0. Installed revision 4b0c1ffd9527d250bfed0c7c0d723af4eeb70f6e, Plasma and KWin 4:6.7.5-0ubuntu1. Native shell PID 264245; installed --check-active completed. Stock plasmashellrc and plasma-org.kde.plasma.desktop-appletsrc both reported unchanged by hash comparison against login baseline. Separate Unity main config and appletsrc exist. Read-only shell layout audit passed on two screens:

| Screen | Physical mode | Logical geometry | Scale | Unity panel / launcher IDs |
|---|---|---|---|---|
| eDP-2, primary | 2560x1600 @165.02 Hz | 0,0 1707x1067 | 1.5 | 3 / 20 |
| HDMI-A-1 | 1920x1080 @60 Hz | 1707,0 1280x720 | 1.5 | 21 / 23 |

Each screen reports org.unityplasma.panel top 24 and org.unityplasma.launcher left 64. This is a live shell scripting audit and KScreen output enumeration, not independent compositor dock geometry, actual reserved work area, screenshot, physical input, hotplug, mixed-DPI, logout cleanup or real shell-only service restart qualification. No installation ZIP supplied here. No runtime changes made after reviewing this evidence.

## Architecture concern raised by operator

Operator expected not to use Plasma panels/widgets. Current candidate explicitly uses libplasma ContainmentItem, Plasma panel views and two stock applets (appmenu and systemtray), plus Kicker application model and native services. It is an alternate plasmashell package, not a standalone desktop shell. Previous milestone remains valid for this implementation only, not a no-containment architecture.

Recommended target for clarification/next design: standalone Unity-owned Qt Quick surfaces for panel, launcher, Dash, menus and desktop, using KWin Wayland, KDE services and native application appearance without Plasma panel views or embedded stock widgets. Preserve existing user account, direct selectable login, no compositor fork and shell-only updates; reuse authoritative rendering QML/artwork and test cases where suitable. KDE layer-shell-qt v6.7.5 src/interfaces/window.h exposes Window::setScreen, setAnchors, setExclusiveZone, setExclusiveEdge, setLayer, setDesiredSize, setKeyboardInteractivity, setMargins; this is an API candidate for independent edge windows, not yet a runtime test. Need qualify per-output reserved workareas, focus, popup positioning and hotplug; replace stock appmenu and tray presentation with native protocol/service integration, and audit Kicker/private task/session dependencies. Clarify boundary of retaining plasmashell for desktop-only support versus removing it entirely before changing the login lifecycle. Do not conflate removing stock widgets with removing all KDE libraries/services.

No replacement shell installed, no live shell restart, no automatic logout. Preserve currently working candidate as a checkpoint, avoid further containment-specific investment pending architecture alignment. Live update and rollback remain pending; a new implementation must qualify them. Earlier Mesa shutdown crash remains unresolved, last normal nested retry passed.

Operator confirmed the standalone target; the boundary is resolved: no plasmashell in final UnityQt session. See standalone-architecture.md. Legacy physical result remains valid only for alternate shell checkpoint.
