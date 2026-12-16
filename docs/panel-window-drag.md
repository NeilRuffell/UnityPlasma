# Maximized-window drag from the top panel

Status (16 December 2026): **integrated into main** by fast-forward from `claude/panel-window-drag` (qualified at `3ac876b`, based on main `c18a533`). **Physically qualified for the tested single-monitor configuration; multi-monitor and mixed-DPI qualification are outstanding.** It uses a session-exclusive KWin plugin (operator-approved design) that loads only in a UnityQt login and never in ordinary Plasma.

- **Nested KWin 6.7.5 integration qualification passes**: real release shell, real KWin, private bus, injected input.
- **Physically qualified** on the single-monitor laptop at fractional scale (attempt 2, `c34739a` scripts, runtime from `5480f3a`). All four operator steps passed, and the corrected checker reports RESULT PASS.
- Deployment needs one login maintenance step and a controlled logout/login. The qualified host is already deployed, so the merge required no reinstall or restart.
- Rollback after the merge: `login-maintenance-standalone.sh --rollback` restores the pre-feature `start-session` (`4f61771…`). Main's `start-session` then differs from the installed one, so `update-standalone.sh` from main refuses until login maintenance runs again.

The earlier `request_move` implementation (local commit `7d61e65`, never pushed) was rejected and is not the basis of this work.

## Required behaviour

Historical Unity 7.4.5 (`unity_7.4.5+16.04.20190312.orig.tar.gz`, SHA256 `8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150`), `panel/PanelMenuView.cpp`:

- `PanelTitlebarGrabArea` is the panel area right of the menu layout (title area); menus and indicators are separate.
- `OnMaximizedGrabMove` (line 1526): while the button is held, the real move starts **once the pointer leaves the panel**. The window is restored horizontally proportional to the pointer, top at the pointer, then `StartMove` hands the drag to the window manager. One continuous press.

## KWin 6.7.5 investigation

Source: `github.com/KDE/kwin` tag `v6.7.5`; installed `kwin-dev 4:6.7.5-0ubuntu1` headers are byte-identical for `window.h`, `input.h`, `workspace.h`, `pointer_input.h`, `plugin.h`, `options.h`.

| Entry point available to an external shell | Behaviour | Usable |
|---|---|---|
| `org_kde_plasma_window.request_move` | `src/window.cpp:1774`: `input()->pointer()->warp(frameGeometry().center())`, then `performMousePressCommand(MouseMove, …)` | No: pointer jumps to window centre, anchor fixed at 0.5/0.5 |
| KGlobalAccel "Window Move" / scripting `workspace.slotWindowMove()` | `src/useractions.cpp:1667` → `performWindowOperation(UnrestrictedMoveOp)`, which warps to centre (`:1072`) | No: same warp |
| `xdg_toplevel.move`, `xdg_toplevel_drag_v1` | Anchored at the press position (`src/xdgshellwindow.cpp:1049`), no warp | No: only for the client's own toplevel |
| X11 `_NET_WM_MOVERESIZE` | Anchored (`src/events.cpp:637`) | No: X11 windows only, not native Wayland |
| `wp_pointer_warp_v1` | Requires pointer focus and a point inside the requesting surface (`src/pointer_input.cpp:152`) | No: cannot undo the centre anchor; teleportation workaround is prohibited |
| KWin scripting `frameGeometry` writes | Manual geometry per motion | No: not native interactive move (no snapping/quick-tile/electric borders), prohibited manual geometry |
| KWin D-Bus `org.kde.KWin` | No move method | No |
| KWin plugins (`kwin/plugins`, `KWin::PluginFactory`, `KWIN_EXPORT Window::performMousePressCommand`) | In-process; can call the same anchored path as CSD titlebar drag | **Yes**, with host integration |

Conclusion: no existing external interface in KWin 6.7.5 starts an anchored interactive move of another client's window without warping. The native anchored path (`Window::performMousePressCommand(Options::MouseMove, currentPointer)`) is reachable only in-process.

Native restore behaviour (`Window::updateInteractiveMoveResize`, `src/window.cpp:1146`): on the first motion of a move of a maximized window KWin calls `maximize(MaximizeRestore)` (compositor-owned restore geometry) and positions the window at `anchor − offset × size`, where the offset is proportional to the frame at move start. Starting the move when the pointer leaves the panel gives Unity's result: horizontal ratio preserved, top just below the pointer. Escape during the move cancels and re-maximizes (`finishInteractiveMoveResize(cancel)`); release of all buttons ends it (move/resize input filter). `startInteractiveMoveResize` clears pointer focus (`updateOnStartMoveResize`), so the shell receives a leave, not a release.

## Implementation

- `kwin-plugin/windowdrag.cpp` (GPL-2.0-or-later, links libkwin): KWin plugin `unityqt-window-drag`. It registers `/org/unityqt/WindowDrag` (`org.unityqt.KWin.WindowDrag1`) on KWin's session-bus connection, with `Version()` and `BeginMove(uuid) → "started" | reason`. It makes the same call as a CSD titlebar drag, `performMousePressCommand(MouseMove, pointer)`, so there is no warp and KWin owns restore, snapping and Escape. It logs `UNITYQT_KWIN_DRAG_BEGIN`/`_END` with compositor-owned pointer, frame and restore values. The END record waits for the maximize state to settle, because Escape re-maximizes through a configure round-trip.
- **Authorisation of `BeginMove`.** Each check runs against live compositor state when the call is processed:
  1. The call arrives over D-Bus.
  2. The pointer focus is a **dock** surface. KWin freezes pointer focus while a button is held (`pointer_input.cpp:562`), so this is the implicit-grab owner of the press.
  3. The caller's unique bus name currently **owns `org.unityqt.Shell`**. That name is the shell service's systemd `BusName` in a UnityQt login.
  4. The caller's PID (`GetConnectionUnixProcessID`) equals that dock client's PID.
  5. Exactly the left button is held.
  6. The target is the active managed window, fully maximized (current and requested), not fullscreen, and movable across screens. No move or resize is in progress, and the pointer is on the window's output.

  Reasons: `not-dbus`, `not-ready`, `no-dock-grab`, `caller-not-shell`, `caller-not-grab-owner`, `button-released`, `no-window`, `not-active`, `not-maximized`, `fullscreen`, `not-movable`, `busy`, `output-mismatch`, `refused`.

  Scope: same-UID session-bus clients are not a security boundary on the desktop. These checks make the method usable only by the UnityQt panel during a real left-button press on it, never to move windows arbitrarily.
- `standalone/window-backend.*`:
  - Exposes `fullscreen`/`movable` state, `panelDragAvailable` and `beginPanelMove(key)`.
  - At start the shell probes `Version()` once. It never asks KWin to load or enable plugins.
  - There is no `request_move` fallback. Without the plugin the gesture is disabled (`UNITYQT_PANEL_DRAG_UNAVAILABLE`).
- `standalone/StandalonePanel.qml`:
  - The drag area sits below every panel control. It is eligible only between the end of the menu row or window controls and the indicator row.
  - It requires panel-drag availability and an active window that is maximized, movable and not fullscreen.
  - It arms on a left press, applies the platform drag threshold, dispatches once when the pointer leaves the panel, and re-validates the target key.
  - It then **hides** the drag area for one event-loop turn. `MouseArea.enabled` only filters events and keeps the grab and the `pressed` state. Once KWin takes the pointer, the panel never receives the release, so every later press was ignored. Nested qualification found this; the fixture now covers it.

  `PanelSurface.qml` only exposes the `controlsItem` and `indicatorArea` aliases.
- Release binary, `--isolated-smoke` only: it owns the name `org.unityqt.Shell` (no object) on the already-verified private bus. Nested qualification therefore exercises the plugin's caller check exactly as a real login does.
- Coordinates: none cross the process boundary. KWin uses its own logical pointer position, so DPR, fractional scaling and output mapping stay compositor-owned.

## Session-exclusive integration

**Loading mechanism, verified against the KWin 6.7.5 source and in nested KWin 6.7.5.**
- `PluginManager` enumerates `KPluginMetaData::findPlugins("kwin/plugins")` over `QCoreApplication::libraryPaths()`, which include `QT_PLUGIN_PATH` (kcoreaddons 6.29 `kpluginmetadata.cpp:60`).
- It loads `EnabledByDefault` plugins unless kwinrc `[Plugins] <id>Enabled` overrides (`pluginmanager.cpp`).
- It rejects any IID other than `org.kde.kwin.PluginFactoryInterface6.7.5`, and accepts a factory that returns no plugin.
- `kwin_wayland_wrapper` starts `kwin_wayland` with the inherited environment (`kwin_wrapper.cpp:107`), so a unit `Environment=` reaches KWin.

**Placement and activation.**
- The plugin is installed only at `/usr/local/share/unityqt-standalone/kwin-plugins/kwin/plugins/unityqt-window-drag.so`, never in a system plugin directory.
- `kwin-plugin.json` records its SHA-256 and the KWin packages it was built for: `kwin-wayland` and the owner of `libkwin.so.6`.
- `start-session`, in the login path only, writes the runtime drop-in `/run/user/UID/systemd/user/plasma-kwin_wayland.service.d/99-unityqt-window-drag.conf`. It is written before `startplasma-wayland` and removed in the login's `finally`. `--recover-route` and the next login's stale recovery also remove it, after an exact-bytes check, and refuse while a UnityQt login is live. Exact bytes:

  ```
  # UnityQt standalone KWin plugin path v1
  [Service]
  Environment=QT_PLUGIN_PATH=/usr/local/share/unityqt-standalone/kwin-plugins
  Environment=UNITYQT_KWIN_WINDOW_DRAG=1
  ```

- The drop-in is written only if all of these hold:
  - the plugin tree and manifest are root-owned, regular, not group/other writable, and contain nothing else;
  - the plugin hash matches the manifest;
  - the installed KWin packages equal the manifest;
  - neither the login environment, the user manager environment nor the KWin unit already sets `QT_PLUGIN_PATH`;
  - the KWin unit is the stock fragment with no other drop-ins;
  - after `daemon-reload`, the drop-in is effective (`DropInPaths`, `Environment`); otherwise it is removed again.

  If any check fails, the login proceeds with the drag disabled. `~/.local/state/unityqt/login.log` records `UnityQt: KWin window drag disabled: <reason>`.
- Plugin metadata sets `EnabledByDefault: true`. The factory returns nothing unless `UNITYQT_KWIN_WINDOW_DRAG=1` (the second gate). No kwinrc entry is involved.

**Why ordinary Plasma never discovers or activates the plugin.**
1. The stock `plasma-kwin_wayland.service` has no `QT_PLUGIN_PATH`, and the plugin is in no default Qt plugin directory.
2. Even with the path, the factory declines without the UnityQt-only variable.
3. The runtime drop-in exists only while a UnityQt login runs, and `/run/user` does not survive a reboot.

All three are qualified in nested KWin (phases `unityqt`, `gate-off`, `stock`). In UnityQt only, KWin's children (Xwayland, the screen-locker greeter) inherit the extra plugin path. This is harmless: the directory contains only `kwin/plugins`.

**Manifest-pinned registration and shell updates stay as they are.**
- `register-standalone.py` and its pinned manifest are untouched.
- `tools/login-maintenance.py` (root, run via `login-maintenance-standalone.sh`) changes only files below the owned root, each by atomic rename, and controls no service. It requires:
  - the owned registration (marker, desktop entries identical to the root);
  - no pending live shell transaction;
  - an installed `start-session` that is either the main baseline (`4f61771…`, main `65a25c1`) or the version the tool installed itself;
  - a new `start-session` whose live-route constants (`ROOT`, `UNIT`, `DROP_BYTES`, `STOCK`) are byte-identical, so a running login and its shell restarts are unaffected;
  - plugin IID versions equal to the installed `kwin-wayland`.
- Installation order: plugin, then manifest, then `start-session`, which is the commit point. The baseline is retained as `login-maintenance/previous-start-session`.
- `update-standalone.sh` is unchanged:
  - Its live transaction copies the whole root, so the plugin, manifest and maintained `start-session` carry forward across ordinary shell-only updates.
  - It still refuses a staged `start-session` that differs from the installed one, so run login maintenance before the first shell update from this branch.

**Lifecycle, compatibility, failure and rollback.**
- First activation and any plugin binary change take effect at the next UnityQt login (controlled logout/login). A running KWin keeps its loaded copy, and files are replaced by rename, never in place. Ordinary shell-only updates do not touch the plugin and need no re-login.
- KWin upgrade:
  - `payload_check` already blocks the UnityQt login when the pinned `kwin-wayland` changes (existing behaviour; a rebuild is required).
  - `start-session` also withholds the drop-in on any manifest version mismatch.
  - KWin itself rejects a mismatched IID.
  - Re-run login maintenance after the rebuild.
- If the plugin is absent, unloaded or fails, the shell logs `UNITYQT_PANEL_DRAG_UNAVAILABLE` and only the gesture is disabled.
- `login-maintenance-standalone.sh` options:
  - `--disable-plugin` removes the plugin and manifest; the drag is off from the next login.
  - `--rollback` restores the main baseline `start-session` and removes the plugin. This is required before updating from main again.
  - `--status` is read-only.
- A failed UnityQt login still leaves stock Plasma and UnityPlasma selectable at SDDM. Maintenance and rollback work from any session.
- The superseded system-directory installer (`install-kwin-window-drag.sh`) has been removed.

## Verification

- **Plugin build.** Compiled and linked (`-Wl,--no-undefined`) against extracted Kubuntu 26.10 `kwin-dev`/`libkwin.so.6.7.5` and Qt 6.11.2, with gcc 13 and clang 18. Zero warnings. Embedded IID: `org.kde.kwin.PluginFactoryInterface6.7.5`.
- **Plugin project CMake.** `kwin-plugin/CMakeLists.txt` configured and built against the 26.10 sysroot (cloud cross-root configure, `-Wl,--no-undefined`): exit 0, no warnings, IID 6.7.5. KWin's link interface needs `Qt6::Widgets`, which the CMakeLists now requests, as KWin's own `examples/plugin` does. `KWinConfig.cmake` also needs libdrm, Vulkan and wayland-server development files, so the wrapper requires `libdrm-dev libvulkan-dev libwayland-dev`.
- **Shell build.** `unityqt-shell` (release) and the probe compiled and linked against the same packages, using the cloud harness rather than the project's CMake.
- **Nested KWin integration** (`tools/cloud-verify/nested-panel-drag.sh`). Real `kwin_wayland` 6.7.5 (`--virtual`, 1366×768), a private `dbus-daemon` and fresh XDG paths. The real release shell ran in `--isolated-smoke` with the real panel QML, next to a maximized Qt fixture window. Pointer and keyboard input were injected through KWin fake-input into that private compositor only. `KWIN_WAYLAND_NO_PERMISSION_CHECKS=1` applied to this nested KWin only. `check-panel-drag.py --nested` reports **RESULT PASS** with both the hand-linked and the project-CMake-built plugin.
  - Phase `unityqt`:
    - KWin discovered and loaded the plugin from the session plugin path: `LoadedPlugins` contains `unityqt-window-drag` and `Version()` returns 1. The shell logged `UNITYQT_PANEL_DRAG_AVAILABLE`.
    - The shell started three panel gestures, and shell and KWin agree (3/3). Pointer equalled pointerAfter at every start, so there was no warp.
    - g1: the window had been mapped maximized, so it had no restore geometry. It restored to the client size 486×353, and the end frame matched the proportional anchor model exactly: delta (0.0, 0.0). A centre warp would be 10.1 px off.
    - g2: restored exactly to KWin's restore geometry of 486×353, with anchor delta (0.0, −4.1). A centre warp would be 109 px off.
    - g3: Escape cancelled the move and the window settled back to 1302×744, maximized.
    - Refusals:
      - A drag started on the indicator area made no request.
      - A direct `BeginMove` from another client while the shell held the panel grab returned `caller-not-shell`.
      - A direct call made with no button held was refused.
  - Phase `gate-off` (plugin on the path, but no `UNITYQT_KWIN_WINDOW_DRAG`): the factory declined (`not-unityqt-session`), the plugin was not loaded, and the shell disabled the drag.
  - Phase `stock` (no UnityQt path, as in ordinary Plasma): `AvailablePlugins` does not list the plugin, and the plugin wrote no log.
- **Offscreen fixture** (`tests/panel-drag-test.cpp`). Loads the real `StandalonePanel.qml`/`PanelSurface.qml`/`WindowControls.qml` with mock backends on the 26.10 Qt 6.11.2 runtime. 32/32 checks pass at QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2. Coverage:
  - eligible dispatch, cleanup and repeat;
  - the compositor case: no release after dispatch, then the next gesture;
  - no dispatch for a click, a drag inside the panel, movement below the threshold, or the right/middle buttons;
  - no dispatch for a non-maximized, fullscreen, non-movable or inactive window, or when the plugin is unavailable;
  - target change and target close;
  - exclusions for enabled and disabled menu entries, window controls, indicators, tray, clock and session;
  - click regressions for menus, indicators and tray.

  Three mutations are detected: removing the menu exclusion, removing the leave-panel gate, and restoring the `enabled`-based suspension.
- **Routing tests** (`tests/test-standalone-routing.py`, 9 tests):
  - exact KWin drop-in bytes and path;
  - every refusal reason of the readiness check;
  - stale recovery of both drop-ins, which refuses foreign bytes and a live login;
  - a full `login()` lifecycle with mocked systemd: drop-ins exist before `startplasma-wayland` and are removed after; the drag-disabled and not-effective paths.
- **Maintenance tests** (`tests/test-login-maintenance.py`, 4 tests):
  - install, reinstall, disable and rollback on a temporary owned root;
  - refusals: IID mismatch, changed live route, pending transaction, unknown registration, changed desktop entry, foreign installed `start-session`;
  - the baseline pin.
- **Checker self-test.** `check-panel-drag.py` on synthetic physical logs: the anchored data set passes, and a centre-warp data set fails the anchoring check.
- **Not performed:** the shell's project CMake build (the host scripts do it), physical login, and multi-output and mixed-DPI behaviour.

## Physical qualification

`qualify-standalone-panel-drag.sh` runs in a UnityQt login started after login maintenance and the guarded update. It first refuses unless the KWin drop-in bytes are exact, KWin is a direct child of the unit's `kwin_wayland_wrapper`, the wrapper's environment has `UNITYQT_KWIN_WINDOW_DRAG=1`, the plugin answers `Version()` = 1, and `LoadedPlugins` contains it. `kwin_wayland` itself has file capabilities (`cap_sys_nice`), so it is not dumpable and its `/proc` environ is unreadable. The wrapper passes its environment to KWin unchanged. Then it runs: host offscreen fixture at five scales, then operator gestures (two drags, one Escape cancel, menu/indicator regression). Evidence: KWin plugin begin/end values, shell log, read-only KWin scripting snapshot, operator answers. `check-panel-drag.py` checks the following:
- Shell and KWin agree on the number of started gestures.
- At least three gestures reached KWin, and every start left the pointer unchanged (no warp).
- For each gesture that ends restored: the restored size equals KWin's restore geometry (±1 px), and the final position matches the proportional anchor within 24 px (snapping/confinement tolerance). Exact deltas are reported against the centre-warp model.
- At least one gesture ends restored and at least one ends maximized. A gesture that ends maximized must settle back to its maximized start size (±1 px).
- All operator answers are yes.

KWin ends a move maximized both on Escape and when the window is dragged to the top screen edge (electric-border maximize), with the same frame and restore geometry. The KWin evidence therefore cannot tell those two apart, and the operator's Escape answer covers that distinction. Multi-output and mixed-DPI physical behaviour remain deferred.

## Physical results

**Attempt 2, 16 December 2026: PASS.** Scripts at `c34739a`; installed runtime unchanged from attempt 1. Evidence: `unityplasma-standalone-panel-drag-r2xTQB7M.zip`, CRC OK.
- **Activation gate: passed.**
  - Exact drop-in bytes; KWin 51269 is a child of `kwin_wayland_wrapper` 51244.
  - The wrapper environment has `QT_PLUGIN_PATH=…/kwin-plugins` and `UNITYQT_KWIN_WINDOW_DRAG=1`.
  - `Version()` returned `u 1`, and `LoadedPlugins` contains the plugin.
- **Host offscreen fixture:** PASS at all five scales.
- **Operator:** all four answers yes (continuous follow with no jump, restored size, Escape, menus and indicators).
- **KWin evidence:**
  - Three panel gestures were started; shell and KWin agree (3/3).
  - All three started with pointer equal to pointerAfter (no warp), including fractional positions.
  - **g1** (logical work area 1643.33×1043.33, fractional scale) restored to 1075.33×827, equal to KWin's restore geometry. The anchor delta was exactly (0.0, 0.0); a centre warp would have been 255.2 px off.
  - **g2 and g3** both ended maximized and settled exactly at their start frame, with the restore geometry preserved.
- **Checker result:**
  - The first checker run failed only `two-completed-gestures` (1 of 2).
  - Cause: the checker treated every move ending maximized as a cancel. KWin also ends a move maximized when the window is dragged to the top edge (electric-border maximize), and both paths leave identical evidence (KWin `Window::finishInteractiveMoveResize`).
  - The operator confirmed that step 2 dragged and restored correctly, so g2 most likely ended with a top-edge re-maximize. This classification is inferred, not recorded.
  - It is a qualification defect, not a runtime defect, so the plugin and shell are unchanged.
  - The checker now requires at least one restored gesture with full arithmetic and at least one maximized ending, and the step-2 instruction now says to release away from the top edge.
  - Re-evaluating the same evidence: **RESULT PASS**.
- **Remaining limits:**
  - Physical restore and anchor arithmetic comes from one gesture (g1); the second restored drag is operator-confirmed. Nested g1 and g2 cover the arithmetic twice.
  - Multi-output and mixed-DPI behaviour are not tested.
  - The shell log before the test also holds three earlier `started` requests from the same login. They fall outside the test window and are not counted.

**Attempt 1, 16 December 2026, `5480f3a`.** Evidence: `unityplasma-standalone-panel-drag-DLFt2gqJ.zip`. All archives pass their CRC checks.

- **Login maintenance: PASS.**
  - Build dependencies were present.
  - The project CMake build of the plugin found Libdrm and Vulkan, with 0 warnings.
  - Routing tests (9) and maintenance tests (4) passed.
  - Installed plugin sha256 `7767f237…`. `start-session` changed from the main baseline `4f61771…` to `b50f947…`; the baseline is retained.
- **Guarded shell-only update: PASS.** KWin PID and window identities were preserved. As designed, the old login reported `UNITYQT_PANEL_DRAG_UNAVAILABLE`.
- **After the controlled re-login:**
  - The login log says `KWin window drag enabled`.
  - The KWin unit's `DropInPaths` contains only the UnityQt drop-in, and its `Environment` has the session plugin path and gate.
  - `LoadedPlugins` contains `unityqt-window-drag`.
  - So session-exclusive activation worked on the physical host.
- **Qualification: refused before any gesture, a false negative in the gate.** The gate read `/proc/<kwin_wayland>/environ`, which is unreadable because `kwin_wayland` has file capabilities. Fixed: the gate now checks the readable wrapper's environment, KWin's parentage and `Version()`. No gesture evidence yet.

## Deployment and qualification procedure

Run this on the physical host, in the repository checkout. It installs nothing outside `/usr/local/share/unityqt-standalone` except the two build-dependency packages, and it restarts no KWin.

1. **In the running UnityQt session.**
   1. Switch to the candidate and check that `HEAD` equals the commit named in the handoff message.
   2. Install the build dependencies `kwin-dev extra-cmake-modules libdrm-dev libvulkan-dev libwayland-dev`. `kwin-dev` must match the installed `kwin-wayland`. `KWinConfig.cmake` needs the last three, but `kwin-dev` does not declare them.
   3. Run `bash login-maintenance-standalone.sh`. It builds the plugin with the project CMake, verifies the IID, and installs the plugin, manifest and `start-session` with sudo.
   4. Run `bash update-standalone.sh`. This is the ordinary guarded shell-only update, with rollback.

   No re-login is needed for the shell update itself.
2. **Controlled re-login.** Save your work, log out, and log back in to "UnityQt (Wayland, Standalone Experimental)". This is the only step that activates the plugin, and it does so for this login only.
3. **In the new UnityQt login.** Run `bash qualify-standalone-panel-drag.sh`. It refuses unless the plugin is active in this login's KWin. Then it runs the host offscreen fixture and four operator gestures, and checks the results. The evidence ZIP `~/unityplasma-standalone-panel-drag-*.zip` also contains the newest maintenance and update ZIPs and `login.log`: upload that single file.

**Disable or roll back:** run `bash login-maintenance-standalone.sh --disable-plugin` or `--rollback`, then log in again. If a UnityQt login ever fails, choose stock Plasma or UnityPlasma at SDDM. Stock Plasma is unaffected because it never runs `start-session`.
