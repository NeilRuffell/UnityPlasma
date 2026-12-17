# Launcher workspace scroll navigation — 16 December 2026

Candidate branch `claude/launcher-workspace-scroll`, from main `5f4f8d5`. Shell-only change: no login maintenance or re-login. This is an operator-requested usability enhancement, **not** Unity 7 parity: Unity 7's workspace switcher icon had no wheel action.

## Behaviour

With the pointer over the launcher's Workspaces icon (the numbered icon above Trash):
- Scrolling up switches to the previous virtual desktop. Scrolling down switches to the next.
- The order is KWin's numerical desktop order, whatever the grid's rows.
- At the first and last desktops, KWin's own *navigation wraps around* setting (`navigationWrappingAround`) applies, as it does for KWin's next/previous desktop shortcuts.
- One conventional wheel detent (120 angle units) moves one desktop. High-resolution wheels add up partial deltas to a detent, as in Plasma's Pager. A partial delta is discarded when the direction reverses or after 1 s without wheel input.
- On a touchpad, one vertical scroll gesture moves at most one desktop. A gesture is delimited by Qt scroll phases, or by a 300 ms pause when the device reports pixel deltas without phases. Kinetic (momentum) events are ignored.
- Horizontal input, and diagonal input that is mostly horizontal, never navigates. It is passed on unconsumed, as before. Vertical input over the icon is always consumed. The icon is outside the launcher's scrolling area, so the pinned icons never scroll from it.
- With one desktop, nothing happens.
- Click (workspace menu), hover tooltip and popup dismissal on press are unchanged. Wheel behaviour elsewhere in the launcher is unchanged.

## Upstream research (installed KWin 6.7.5, Plasma 6.7.5, Qt 6.11.2)

- KWin's D-Bus `org.kde.KWin.nextDesktop()`/`previousDesktop()` (`src/dbusinterface.cpp`) call `VirtualDesktopManager::moveTo(Direction::Next/Previous)` with the default `wrap = true` (`src/virtualdesktops.h`). They therefore always wrap and ignore the user's setting, so they are **not** used.
- KWin's own shortcuts call `moveTo(Direction::Next/Previous, isNavigationWrappingAround())`. `next()`/`previous()` walk the ordered desktop list (`m_desktops`), not the grid (`src/virtualdesktops.cpp`).
- Plasma's Pager (`applets/pager/qml/main.qml`, v6.7.5) adds up `angleDelta` in 120-unit steps and moves through pages in numerical order. It falls back to horizontal delta, and its wrap comes from its own applet setting.
- The implementation follows KWin's shortcut semantics exactly. It takes the next/previous desktop in the order of `VirtualDesktopManager.desktops`, honours `navigationWrappingAround`, and sets `VirtualDesktopManager.current`. This is the same native switch the workspace menu already uses, so KWin's switching animation and OSD settings apply unchanged. There are no key events, shortcut dependencies, fixed counts or ids, and no new dependencies.

## Implementation

- `standalone/workspace-backend.{h,cpp}`: the existing `WorkspaceBackend` now also reads `navigationWrappingAround` in its existing `GetAll` snapshot, and listens for `navigationWrappingAroundChanged`. It adds `navigate(step)` and a pure `navigationTarget()`. There is no separate state model: navigation uses the backend's KWin snapshot. Detents that arrive before KWin confirms a switch build on the pending target. They are queued behind the in-flight switch and coalesced, so rapid detents end on the cumulative desktop without being lost or repeated. The snapshot is refreshed on every KWin signal, so additions, removals, wrap changes and external switches apply without a restart. Journal markers: `UNITYQT_WORKSPACE_NAVIGATE <step> to <id>` or `... none <count> <wrap>`, plus `UNITYQT_WORKSPACE_WRAP`.
- `containments/launcher/contents/ui/LauncherSurface.qml`: `onWheel` on the existing Workspaces `MouseArea` turns wheel input into `workspaceScrolled(step)`. Appearance is unchanged.
- `standalone/StandaloneLauncher.qml`: forwards `workspaceScrolled` to `unityWorkspaces.navigate`.

## Qualification

`bash qualify-standalone-launcher-workspace-scroll.sh` (automated) runs the following:
- Offscreen fixture `tests/launcher-workspace-scroll-test.cpp` at 1, 1.25, 1.5, 1.75 and 2 scale. It loads the real launcher QML with a recording mock backend and sends real `QWheelEvent`s. It checks detents in both directions, multi-detent events, high-resolution partial and accumulated input, reversal and stale partial deltas, horizontal and diagonal input, touchpad gestures with and without phases, and momentum. It also checks that the launcher does not scroll from the icon, that ordinary launcher wheel scrolling still works without navigating, that the icon hides when no workspaces are available, and the hover tooltip, press dismissal and click-menu regressions. Evidence level: fixture.
- `tests/workspace-navigation-test.cpp` runs through `tools/run-workspace-navigation-test.sh`. It drives the production `WorkspaceBackend` against a nested virtual `kwin_wayland` 6.7.5 on a private D-Bus with fresh XDG paths, so the host's desktops and kwinrc are untouched. It covers a single desktop (wrap off and on), additions seen without restart, next/previous order, first/last boundaries with wrap off and on, wrap-setting changes, a two-row grid (still numerical order), three rapid detents, external switches, removal and addition, and removal of the current desktop. Evidence level: nested compositor.

Physical: `... begin` snapshots KWin's desktop configuration and the shell invocation. The operator scrolls. `... end DIR` checks the journal markers and native switch replies, and checks that the configuration is unchanged and the shell was not restarted.

### Results

- 16 December 2026, host (Kubuntu 26.10, KWin 6.7.5, Qt 6.11.2):
  - Offscreen fixture: PASS at all five scales (`evidence/standalone-workspace-scroll-auto-X54fFvsI`).
  - Nested KWin: 28/28 PASS.
- One fixture defect was found and fixed during development: identical event timestamps made the launcher's Flickable ignore the second wheel pair. No runtime change.
- Physical, 16 December 2026: runtime `0ebb9d0`, installed by the guarded shell-only update (`evidence/standalone-live-update-ui2nh5l4`, PASS: identical KWin and existing window identities).
  - Setup: single monitor, 2 desktops, wrapping off.
  - The operator reports all six checks good. These were wheel next/previous with the boundary, touchpad gestures, horizontal input, launcher scrolling, and the click menu, tooltip, native animation and OSD.
  - Journal check (`evidence/standalone-workspace-scroll-physical-cYQWuy1g`): 5 navigations, every one answered by a native switch reply, with no failures. The 3 further replies were workspace-menu selections. One no-wrap boundary was logged at the first desktop. The desktops, rows and wrap setting were unchanged, the shell was not restarted, and it ended on the starting desktop.
  - A no-wrap boundary at the last desktop was not logged during the physical window; the nested KWin test covers it.
  - The checker first reported FAIL because it counted menu switches as wheel navigation. That checker defect is corrected, with no runtime change; the raw first verdict is retained as `~/unityplasma-standalone-workspace-scroll-physical-cYQWuy1g-checker-v1.zip`.
  - Wrapping on was not exercised physically, to leave the operator's setting untouched; the nested KWin test covers it.

## Limitations

- The tested direction does not follow the `inverted` (natural scrolling) flag, the same as Plasma's Pager.
- KWin's D-Bus `current` describes the active output. Per-output virtual desktops on multiple monitors are not qualified; they belong with the monitor work.
- Rapid detents are coalesced: KWin animates to the final desktop rather than through each intermediate desktop.
