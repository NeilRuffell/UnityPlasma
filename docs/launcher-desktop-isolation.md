# Launcher virtual-desktop isolation — 16 December 2026

Runtime `34a6d8becff417591d6ed3320635c51b045a804f`, from candidate branch `claude/project-thread-nl2y0m`. **Physically qualified on the single-monitor host and merged into main with the operator's approval (16 December 2026).** Multi-monitor and mixed-DPI qualification are outstanding.

## Defect

Found in physical use. The launcher showed running markers for applications whose windows were on other virtual desktops. Window counts (pips), grouping and the group spread also included those windows.

## Required behaviour

- Show running markers only for windows on the current virtual desktop, and count only those windows.
- Update at once when the desktop changes, including through native touchpad gestures.
- Keep pinned icons on every desktop.
- Handle applications whose windows are spread across several desktops, windows set to appear on all desktops, and windows that move between desktops.
- Keep launcher interactions, grouping, pinning, ordering and appearance unchanged.

## Investigation (Kubuntu 26.10, KWin 6.7.5, plasma-wayland-protocols 1.21.0)

- The standalone launcher gets its windows from `WindowBackend`. This is the shell's direct `org_kde_plasma_window_management` v13 client, shared by the panel and the launcher. `StandaloneLauncher.qml` filters these windows by output and then hands them to `LauncherSurface.qml`, which handles grouping, pins and markers. The legacy Plasma containment (`containments/launcher/.../LauncherTaskTracker.qml`) is not used by UnityQt and was left alone.
- KWin already sends each window's desktop membership on that same connection: `virtual_desktop_entered` / `virtual_desktop_left` carry desktop ids. `WindowBackend` ignored these events. In KWin 6.7.5 (`src/wayland/plasmawindowmanagement.cpp`, `src/window.cpp`):
  - A window on all desktops has an empty membership plus the `on_all_desktops` state.
  - Initial membership is sent before `initial_state`.
  - A move adds the new desktop before it removes the old one.
- KWin publishes which desktop is current through `org_kde_plasma_virtual_desktop_management` (v4). This interface is not in KWin's restricted list, so the shell's desktop entry needs no new authorization.
  - KWin 6.7 supports per-output virtual desktops. Each output's current desktop is the one that most recently sent `output_entered` for it.
  - `activated`/`deactivated` follow KWin's active output.
  - Changes are committed with the manager's `done` event.
- The existing `WorkspaceBackend` reads KWin's D-Bus `VirtualDesktopManager.current` for the workspace selector and for overlay dismissal. That value is debounced and asynchronous, arrives on a different channel from the window events, and always describes the active output. The Wayland state is the one libtaskmanager uses. It is ordered together with the window events and correct for each output, so the launcher uses it. `WorkspaceBackend` is unchanged.

## Implementation

- `standalone/window-backend.{h,cpp}`:
  - Records each window's desktop ids. Every entry gains `desktops` and `onAllDesktops`; the latter is true for the `on_all_desktops` state or an empty membership, which is KWin's rule.
  - Binds the virtual desktop manager (v4 when advertised, otherwise the advertised version) and tracks each desktop's `activated` state and each output's last `output_entered`.
  - Publishes `outputDesktops` (output name → desktop id) and `activeDesktop` only on a protocol `done`, so nobody sees the moment between `deactivated` and `activated`.
  - Emits `entriesChanged` once per Wayland dispatch instead of once per event. A multi-event KWin update, such as a move, is therefore never seen half-applied. Consumers see the same final state as before.
- `standalone/StandaloneLauncher.qml`:
  - `currentDesktop` is the desktop on this launcher's own output, falling back to KWin's active desktop. Windows that are not on it are dropped before the output filter and before grouping.
  - Pins come from the application catalog and are unaffected. A pinned application with no window on this desktop shows no marker, and clicking it launches, exactly as for a pinned application that is not running.
  - With no virtual-desktop state the launcher is unfiltered, which is the previous behaviour.
  - It logs `UNITYQT_LAUNCHER_DESKTOP {output, desktop, windows, groups}` once per settled change.
- No change to `LauncherSurface.qml` (appearance, interactions, grouping, pin order), the panel, the panel-drag plugin, the session registration or `start-session`.
- `CMakeLists.txt` generates `plasma-virtual-desktop.xml` client code for both shell targets, and adds the `launcher-desktop-test` and `unityqt-desktop-fixture` test targets.

**Deployment:** shell-only. Use the guarded `update-standalone.sh`. No login maintenance, logout/login, KWin restart or desktop-entry change is needed. `versions.json`, `start-session` and the desktop entries are unchanged, so the transaction's login-route guard is satisfied.

## Cloud evidence

All against extracted Kubuntu 26.10 packages (`tools/cloud-verify`).

| Level | Result |
|---|---|
| Compile/link, release and probe shells, 26.10 Qt 6.11.2 / KWin 6.7.5 headers | PASS; no new warnings in `window-backend.cpp` |
| Offscreen fixture `tests/launcher-desktop-test.cpp` (real `StandaloneLauncher.qml` + `LauncherSurface.qml`, mock KWin-shaped backend, named output `eDP-1`) | 17/17 checks at each of DPR 1, 1.25, 1.5, 1.75, 2 (85/85) |
| Fixture mutations (filter removed; all-desktops ignored; per-output ignored; active-desktop fallback removed; filtering with no desktop state) | 5/5 detected |
| Nested KWin 6.7.5 (`nested-launcher-desktops.sh`, real release shell, three desktops, five fixture windows of four applications) | 11/11 steps PASS |
| Panel-drag regressions (nested KWin and offscreen at DPR 1 and 2) | PASS |

Fixture checks:
- Markers and pips per desktop for split, multi-desktop and all-desktops windows.
- The active marker only for the current desktop.
- Moves in both directions.
- `on_all_desktops` with and without cleared membership.
- Per-output precedence, fallback, and the unfiltered case.
- Pinned order preserved on every desktop.
- The update happens synchronously on the state notification, with no event-loop turn.
- Real clicks: a spread contains only current-desktop windows; a single window activates; a pinned application running only elsewhere launches.

Nested steps:
- Baseline, then windows distributed with KWin scripting.
- D-Bus `VirtualDesktopManager.current` switch: first matching launcher state 9 ms after the call.
- KWin's own Ctrl+Meta+Left/Right desktop shortcuts, the `VirtualDesktopManager::setCurrent` path that touchpad gestures also use. The first matching state arrives about 90 ms after the key sender started, including process start and chord delays.
- Window arriving and leaving the shown desktop.
- All-desktops cleared: KWin keeps the window on the current desktop only.
- Shell alive, window protocol never disconnected.

Placement and state use `tools/live-desktop-fixture.py`, the same helper as the physical run.

Not covered in the cloud: real touchpad gestures (fake input has no swipe), multiple physical outputs with per-output desktops enabled, and launcher art (the cloud stage has none).

## Physical qualification

From the selected UnityQt session (shell-only update, no re-login):

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin claude/project-thread-nl2y0m && git checkout --detach 34a6d8becff417591d6ed3320635c51b045a804f && bash update-standalone.sh && bash qualify-standalone-launcher-desktops.sh
```

The run produces one archive, `~/unityplasma-standalone-launcher-desktops-XXXXXXXX.zip`. It includes the newest live-update ZIP.

`qualify-standalone-launcher-desktops.sh`:
1. Checks that the installed shell is this revision.
2. Runs the offscreen fixture on host Qt at five scales.
3. Needs at least two desktops.
4. Switches to desktop 1 and opens five small "UnityQt LDT" windows. It moves only those windows with KWin scripting and switches desktops through KWin's D-Bus manager.
5. Asks the operator for two native touchpad swipes and three yes/no answers.
6. Returns to the starting desktop and closes its windows.

`tools/check-launcher-desktops.py --physical` compares the launcher's journal state with the expected state at every step. It ignores the operator's own windows and pins, and requires every answer to be "yes".

## Physical results

Archive `unityplasma-standalone-launcher-desktops-1FaXjRNA.zip` (sha256 `e735502d…c3d4`, 26 entries; every CRC checked). Exit status 0, checker RESULT PASS, 0 failures.

- Revision: the checkout and installed shell are both `34a6d8b`. Host packages: KWin 6.7.5, plasma-wayland-protocols 1.21.0, Qt 6.11.2.
- Deployment: the included live-update ZIP (`WDArJN66`) prepared `34a6d8b` and passed as a shell-only update. KWin and the existing windows kept their identities, and the previous runtime was retained. No re-login.
- Host offscreen fixture: RESULT PASS at DPR 1, 1.25, 1.5, 1.75 and 2.
- Shell: bound desktop protocol v4; `UNITYQT_RELEASE_READY`; the window protocol never disconnected; the same shell invocation was alive at the end.
- The host has three desktops and output `eDP-2`. All 11 steps passed:
  - baseline and distribution;
  - D-Bus switches out and back, with the launcher first matching 28 ms and 27 ms after the call;
  - two native touchpad swipes;
  - a window arriving at and leaving the shown desktop, 40 ms each;
  - all-desktops cleared, then checked on another desktop (32 ms);
  - final return.
- Swipe step times run from the prompt, so they include operator reaction time. The direct measure: after each of KWin's 18 desktop-state changes in the run, the launcher's indicator line followed within 0–6 ms. The exception is the first startup publication, which took 65 ms.
- The operator's own pinned applications (Firefox, Dolphin, Konsole) and their windows showed per-desktop counts in the journal. Operator answers were yes, yes, yes:
  - markers changed at once during both swipes;
  - pinned icons stayed present and in order on both workspaces;
  - launcher clicks, menus, pin drag and appearance were unchanged.

No defect was found. Nothing was reinstalled or retested for the merge.

## Limitations

- Multi-monitor, mixed-DPI and per-output desktop mode are implemented from KWin's protocol but not physically exercised. They remain outstanding with the monitor work.
- When per-output desktops are on, the D-Bus based overlay dismissal still follows KWin's active output; that is unchanged.
- Clicking a pinned application whose windows are all on another desktop launches a new window. It does not switch desktops.
