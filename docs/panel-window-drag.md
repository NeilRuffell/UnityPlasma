# Maximized-window drag from the top panel

Status (16 December 2026): candidate on `claude/panel-window-drag`, based on main `c18a533`. Compiled and linked against Kubuntu 26.10 packages; offscreen fixture passed. **Not yet run on KWin, nested or physical.** Requires an operator-approved one-time host integration (below).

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

- `kwin-plugin/windowdrag.cpp` (GPL-2.0-or-later, links libkwin): KWin plugin `unityqt-window-drag`, **EnabledByDefault false**. Registers `/org/unityqt/WindowDrag` (`org.unityqt.KWin.WindowDrag1`) on KWin's bus connection: `Version()` and `BeginMove(uuid) → "started" | reason`. Live checks at request time: caller PID equals the PID of the dock surface that holds the pointer focus (frozen while a button is held, i.e. the implicit-grab owner); exactly the left button pressed; target is the active managed window, fully maximized (current and requested), not fullscreen, movable across screens; no move/resize in progress; pointer on the window's output. Then `performMousePressCommand(MouseMove, pointer)` — the CSD titlebar path. Logs `UNITYQT_KWIN_DRAG_BEGIN`/`_END` with compositor pointer/frame/restore values. Fails closed on a KWin version mismatch (plugin IID embeds `6.7.5`).
- `standalone/window-backend.*`: exposes `fullscreen`/`movable` state, `panelDragAvailable`, `beginPanelMove(key)`. At start the shell probes `Version()`; if absent it asks the running KWin to load the installed plugin through KWin's `org.kde.KWin.Plugins.LoadPlugin`. No configuration is written. No `request_move` fallback: without the plugin the gesture is disabled.
- `standalone/StandalonePanel.qml`: z-ordered below all controls; eligible only between the end of the menu row / window controls and the indicator row; requires panel-drag availability and an active maximized, movable, non-fullscreen local window. Arms on left press, applies the platform drag threshold, dispatches once when the pointer leaves the panel, re-validates the target key, and releases its client-side grab immediately after dispatch. `PanelSurface.qml` only exposes `controlsItem`/`indicatorArea` aliases.
- Coordinates: none cross the process boundary; KWin uses its own logical pointer position, so DPR/fractional scaling and output mapping stay compositor-owned.

## Host integration (requires approval)

`install-kwin-window-drag.sh` builds against installed `kwin-dev` (requires `kwin-dev` and `extra-cmake-modules`), checks the IID names the installed KWin, refuses package-owned paths, and installs one root-owned file: `$(qtpaths6 --query QT_INSTALL_PLUGINS)/kwin/plugins/unityqt-window-drag.so`. Stock Plasma does not load it (disabled by default; no kwinrc entry is written). Removal: `bash install-kwin-window-drag.sh --remove`. A KWin package upgrade makes KWin reject the stale plugin (gesture disabled) until rebuilt; a changed plugin binary takes effect at the next KWin start (next login), while the first install is picked up by the running KWin when the shell restarts.

Alternative considered: session-scoped `QT_PLUGIN_PATH` drop-in for `plasma-kwin_wayland.service` from `start-session`. Stronger isolation, but changes the manifest-pinned login route (the live transaction refuses `start-session` changes) and needs a re-login; not chosen for the first candidate.

## Verification so far

- Plugin: compiled and linked (`-Wl,--no-undefined`) against extracted Kubuntu 26.10 `kwin-dev`/`libkwin.so.6.7.5`, Qt 6.11.2, gcc 13 and clang 18, zero warnings; embedded IID `org.kde.kwin.PluginFactoryInterface6.7.5`.
- Shell: `unityqt-shell` (release) and `unityqt-shell-probe` compiled and linked against the same packages (cloud harness, not the project's CMake; no runtime).
- `tests/panel-drag-test.cpp`: offscreen fixture loading the real `StandalonePanel.qml`/`PanelSurface.qml`/`WindowControls.qml` with mock backends, run on the 26.10 Qt 6.11.2/Kirigami runtime at QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75, 2: 30/30 checks pass at each. Covers eligible dispatch, cleanup, repeat, click, inside-panel drag, threshold, right/middle buttons, non-maximized, fullscreen, non-movable, inactive, plugin unavailable, target change and target close, enabled and disabled menu entries, window controls, indicator, tray, clock and session exclusions, and menu/indicator/tray click regressions. Mutations removing the menu exclusion or the leave-panel gate are detected.
- `tools/check-panel-drag.py` unit-checked with synthetic logs: anchored data pass; a centre-warp data set fails the anchoring check.
- Not performed: project CMake configure/build, nested KWin, physical. KWin behaviour (no warp, anchoring, restore, Escape) is unverified until physical evidence.

## Physical qualification

`qualify-standalone-panel-drag.sh` (in the UnityQt session, after the guarded update): host offscreen fixture at five scales, then operator gestures (two drags, one Escape cancel, menu/indicator regression). Evidence: KWin plugin begin/end values, shell log, read-only KWin scripting snapshot, operator answers. `check-panel-drag.py` asserts: shell and KWin agree; pointer unchanged by the start call; restored size equals KWin's restore geometry; final position matches the proportional anchor within 24 px (snapping/confinement tolerance, exact deltas reported against the centre-warp model); cancel returns to maximized. Multi-output and mixed-DPI physical behaviour remain deferred.
