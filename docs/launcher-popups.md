# Launcher tooltips and quicklists — candidate, 16 December 2026

Branch `claude/project-thread-71o2ky` from main `b23bddb`. Shell-only change: deployed with `update-standalone.sh`, no login maintenance and no re-login. **Physically accepted by the operator at runtime `c6f5d3c`; not merged, pending final review.**

This replaces the provisional Qt Quick Controls launcher popups (see the 2025 [group-quicklist](group-quicklist.md) candidate, which called its menu styling provisional) with Unity 7 tooltips and quicklists, and removes panel indicator and tray hover tooltips.

## Root cause of the reported defects

Both defects come from how Qt Quick Controls popups meet a LayerShellQt dock surface (Qt 6.11.2, QtWayland, KWin 6.7.5), confirmed by a nested KWin experiment and the Qt sources.

- **Tooltips clipped horizontally.** `Controls.ToolTip` defaults to `popupType: Popup.Item`. It is drawn inside the launcher's own 64 px wide scene, so no compositor window exists and anything past the launcher's edge is cut off.
- **Context menus at the launcher bottom.** `Controls.Menu` with `Popup.Window` creates a `QQuickPopupWindow` whose positioner anchor rectangle is the bounding rectangle of the popup's parent item: `parent: root`, the whole launcher. For a menu window, QtWayland anchors at that rectangle's bottom-left edge and allows flip and slide. The menu therefore opened below the whole launcher whichever icon was clicked; in the experiment, a tile at y 200 produced a menu at (64, 712).
- **Every Qt popup window is also moved by default.** QtWayland's default `xdg_positioner` uses a 1×1 anchor rectangle with anchor top-right (+1 px) and `slide_x | slide_y`. KWin slides xdg_popups into the work area, which excludes the dock's exclusive zone. Unity's tooltip, at x 49 so that its arrow overlaps the launcher, was pushed to x 64, and popups near the bottom slid upwards.

## Architecture

- `standalone/unity-popup.{h,cpp}` holds the shared infrastructure.
  - `ChromeSpec` describes either popup type, and `chromePath` and `renderChrome` draw it: anchor, rounded body, tint, dots, radial highlight, blurred shadow and outline.
  - `tooltipLayout` and `quicklistLayout` are Unity's geometry and positioning algorithms.
  - `PopupWindow` is a frameless `QWidget` shown as an `xdg_popup` child of the launcher's layer surface (LayerShellQt `get_popup`). It is placed with an explicit positioner through QtWayland's documented `_q_waylandPopup*` window properties: a 1×1 anchor rectangle at the computed point, top-left anchor, bottom-right gravity and constraint adjustment 0. QtWayland re-reads these on every `setGeometry`, so the position Unity computes is the position KWin maps. There are no offsets, forced sizes or timers.
  - `Tooltip` (`Qt::ToolTip`, input transparent) and `Quicklist` (`Qt::Popup`, with grab, keyboard and dismissal) derive from `PopupWindow`.
- `standalone/launcher-popups.{h,cpp}` holds the shell logic.
  - `LauncherPopupHost`, one per launcher surface, implements TooltipManager and the quicklist lifecycle, and logs JSON evidence: `UNITYQT_LAUNCHER_TOOLTIP` and `UNITYQT_QUICKLIST_OPEN`, `UPDATE`, `ACTIVATE` and `DISMISSED`.
  - `buildQuicklist` implements `ApplicationLauncherIcon::GetMenus` ordering.
  - `LauncherEntryModel` implements LauncherEntryRemoteModel and LauncherEntryRemote for `com.canonical.Unity.LauncherEntry` plus D-BusMenu.
- The existing native-menu infrastructure (`native-menu.cpp`) was examined. It provides the same transient-parent pattern for QMenu, but QMenu takes its position from Qt's default positioner and draws in QStyle, so it could not be reused for Unity artwork. The new code reuses its lifecycle rules: a transient parent, dismissal on outside click and Escape, and no activation of stale items.
- Identity, window management and pins are reused, not duplicated.
  - Desktop identity comes from `pinIdentityForApp` and `desktopIdFor`.
  - Window rows are the launcher's per-desktop `entriesFor`.
  - Selection goes through `windowSelected` → `unityWindowBackend.request(key,"activate")`, and Quit through `windowCloseRequested`.
  - Lock and Unlock go through `pinChangeRequested` → `ApplicationCatalog::setPinned`, the persistent pin store.
  - Static actions come from `KService::actions()` and run through `KIO::ApplicationLauncherJob(KServiceAction)`, behind the same launch gate as application launches.
- AGENTS native-controls rule: these two popups are Unity-specific artwork, so custom rendering is used, as the operator directed in this task. All generic menus remain native QStyle QMenu. No font family is hard-coded; text uses the application's font.

## Upstream sources

Unity 7.4.5 (orig tarball sha256 `8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150`). The relevant files are identical to 3v1n0/unity master `6d92a70d6539d1aed1fb0b07c02293f173e642f6`. SHA-256 prefixes:

| File | sha256 (first 16) | Used for |
|---|---|---|
| launcher/Tooltip.cpp | `40e2d69d7a360188` | anchor 14×18, text padding 8, minimum text width 100, tint/highlight/outline, CalculateX/Y |
| launcher/TooltipManager.cpp | `373fe1f29ebd162d` | 500 ms first show, immediate afterwards until the launcher is left or clicked; none for an open Dash |
| launcher/QuicklistView.cpp | `a4725aebfdeb6343` | anchor 10×18, `_top_size` 4, padding corrections, minimum width 140, dots, SetQuicklistPosition screen-edge displacement, keyboard navigation |
| launcher/QuicklistMenuItem.cpp/.h | `0ce59211240e0b39` / `30abb5b6a4544022` | indent 16, margin 4, prelight with knocked-out text, check/radio marks, disabled 0.35, accelerators |
| launcher/QuicklistMenuItemLabel.cpp | `42eeef35edcae3bb` | label extents |
| launcher/QuicklistMenuItemSeparator.cpp | `16098e073cbe1946` | separator 64×7, white 0.25 effective |
| launcher/QuicklistManager.cpp | `e9344d49e6beab7b` | one quicklist at a time, hide tooltip when shown |
| launcher/CairoBaseWindow.cpp | `c5271fbb2b4386c2` | shadow 8 (decoration ActiveShadowRadius), 80 ms fade, blur behind |
| launcher/ApplicationLauncherIcon.cpp | `fc71dc8131213a10` | GetMenus order, Lock/Unlock labels, exporter quit replacement, windows listed only for two or more |
| launcher/LauncherEntryRemote.cpp | `7db299dda7c4f090` | per-sender entry, quicklist path changes |
| launcher/LauncherEntryRemoteModel.cpp | `ddec0f1dbe237bf0` | Update from any sender/path, removal on NameOwnerChanged |

The task message referred to attached screenshots, but **none were received**. Visual fidelity therefore rests on the upstream source alone. No matched reference capture or pixel comparison exists yet, and no fidelity score is claimed.

## Deviations and limits

- The chrome is rendered from vector paths at the window's device pixel ratio. The highlight centre uses the logical width; the outline is 1 DIP. The blur radius follows nux `round(8·dpr/2)`. There are no image assets.
- Blur behind uses KWin's blur protocol through `KWindowEffects` where it is available, with Unity's opaque tint otherwise.
- The fade applies on show only; hiding is immediate.
- Quicklist content:
  - The application row has accelerators disabled, as upstream.
  - Window rows are listed only for two or more windows, as upstream.
  - The former "Move Up/Down" quicklist rows were removed; pin dragging remains.
  - Quit closes the group's windows on the current desktop, as before.
  - There is no "Add to Dash", and per-action `OnlyShowIn` is not filtered.
  - Plasma's generic application actions (Open New Window, Places, Recent Files, media controls, Mute) were added later; see [application-actions.md](application-actions.md).
- Submenus in exporter quicklists are not shown, as in Unity's launcher quicklist.
- A desktop switch closes an open quicklist, so stale window rows are never activated.
- Multi-monitor: each launcher surface has its own host, and popups are parented to that output's surface. Quicklist screen-edge displacement uses that launcher's height. This is not physically tested (no second monitor).

## Indicator and tray tooltips

Removed rather than hidden:
- The `Controls.ToolTip` bindings in `StandalonePanel.qml`.
- The indicator `tip` field, renamed `accessibleName`, which is used only for accessibility.
- Tray `ToolTip` property decoding, the `NewToolTip` subscription and the `tooltipTitle`/`tooltipText` model fields.

Menus, activation and scrolling are unchanged. `tools/check-standalone-tray.py` and the panel fixtures assert that the fields are gone, and the offscreen run greps the three sources.

## Results (cloud, 16 December 2026)

Evidence level is stated per line; none of this is physical evidence.

- **Offscreen fixture** `tools/cloud-verify/run-launcher-popups-test.sh` (`tests/launcher-popups-test.cpp`): 88/88 checks at each of QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2, plus 2 static checks. It covers:
  - geometry goldens and edge displacement;
  - chrome at every DPR;
  - GetMenus order, toggles, quit replacement and separators over 64 combinations;
  - desktop actions discovered and executed through KIO (marker file);
  - pins persisted and reloaded;
  - exporter Update, GetLayout, live LayoutUpdated, Event and disconnect removal on a private dbus-daemon;
  - the real launcher QML with the real host: hover delay, immediate switch, leave, right-click placement, current-desktop window rows, keyboard and pointer selection, Lock/Unlock, Quit, Escape/Left/close dismissal and closing on desktop switch.
- Offscreen artefact: with QT_SCALE_FACTOR ≥ 1.75, Qt's offscreen platform re-delivers a mis-scaled synthetic hover when a popup maps. The check records the tooltip at the state change; the nested KWin run covers the real case.
- **Existing regressions:** `run-launcher-desktop-test.sh` passes at all five scales with 5/5 mutations detected.
- **Nested KWin 6.7.5** `tools/cloud-verify/nested-launcher-popups.sh`: 45/45 checks at scale 1 (1366×768) and scale 1.5 (1366×480 logical), using the real release shell, a private bus and fake input on a private socket only. KWin's own stacking order confirms:
  - tooltips at x 49 (not slid to 64), with the arrow on the icon centre;
  - the 500 ms first delay and the immediate second tooltip;
  - no oscillation with the pointer inside the tooltip's extent, and hiding on leave;
  - the quicklist beside the clicked icon, with rows, arrow tip and bottom-edge displacement at 1.5;
  - Down/Down/Return activating the first window through KWin, and Escape dismissing.
- The nested driver now keeps one fake pointer per phase. KWin does not carry pointer focus across separate fake-input devices, which earlier hid the leave events.
- KWin's ScreenShot2 is not available in the sysroot, so there are no compositor screenshots. Offscreen window grabs are written next to the fixture logs.
- The project CMake targets (`launcher-popups-test`, `unityqt-launcher-entry-fixture`) are not built in the cloud. They are built by the host qualification script.

## Physical qualification

From the UnityQt session. This is a shell-only update, so no logout is needed:

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin claude/project-thread-71o2ky && git checkout claude/project-thread-71o2ky && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-launcher-popups.sh
```

The script:
- builds and runs the host offscreen fixture at five scales;
- opens two "UnityQt LQP" fixture windows and a LauncherEntry exporter that adds test rows to the first pinned application;
- guides 14 short pointer and keyboard steps, waiting for the shell's journal markers;
- reads popup and window geometry from KWin;
- asks eight questions;
- writes `~/unityplasma-standalone-launcher-popups-XXXXXXXX.zip`, checked by `tools/check-launcher-popups.py --physical`.

Steps 11 (an application's own action) and 12 (Lock/Unlock of an unpinned application) are optional because they launch or pin the operator's own applications.

## Physical results — 16 December 2026

Archive `unityplasma-standalone-launcher-popups-aGzEhBhh.zip` (551423 bytes, sha256 `21187f5992b8d9100e27e2f05f84d8936431ba6a1b923be6bb42353ed4e10ebb`, CRC clean, 88 entries).

- Runtime and checkout `c6f5d3c`, KWin 6.7.5, one output eDP-2 at 1707×1067 logical, scale 1.5.
- Host offscreen fixture: 88/88 at each of the five scales.
- Shell not restarted.
- The operator accepted appearance, placement, hover behaviour, interaction, indicator tooltip removal, existing functionality and the optional application actions (Firefox "New Private Window", and Lock/Unlock).

The archive's own checker run (`result.txt`) reported exit 1 with five failures. None of them is a runtime defect:

| Check | Finding |
|---|---|
| operator: appearance, placement, optional | **Checker defect.** The answer "yes perfect" was rejected because the checker required exactly "yes". It now decides on the first word. |
| second tooltip replaces the first | **Sampling and checker defect.** The shell journal shows the operator moving up through five icons, ending at Dolphin at 16:55:42.457; the sample ended at 42.997. KWin listed two tooltip popups: Dolphin (y 94, the live tooltip) and Konsole (y 153), which the shell had replaced at 42.457. A launcher has a single tooltip window, so two can only be one live window and one closing window. KWin's default "Fading popups" effect keeps a closed popup as a deleted window for 600 ms (`animationTime(150) * 4`, KWin 6.7.5 `fadingpopups/main.js`). The Konsole popup was gone in the next sample. The checker also compared against the last non-alpha tooltip of the whole log instead of the tooltip current at the sample. |
| tooltip hidden after leaving the launcher | **Unsynchronised sample, inconclusive.** The sample was taken a fixed 3 s after the prompt was printed. Neither the shell journal nor the script records when the pointer actually left, and the Dolphin tooltip was still mapped at 46.720. The next tooltip (16:55:52.173) was the test icon's alone, with none for the icons in between, so the pointer had left the launcher before re-entering at the test icon. That does not show whether it had left by 46.720. The operator confirmed that tooltips hide on leaving, and nested KWin checks hiding on leave at scales 1 and 1.5 with synchronised input. |

**Conclusion: no runtime defect is established; runtime is unchanged.**

The qualification tooling now:
- records KWin's `deleted` flag in popup samples;
- records each sample's start and end time;
- waits longer than the fade before a sample that follows a popup change;
- synchronises the leave sample with an Enter press from the operator;
- picks the reference tooltip by timestamp;
- accepts affirmative answers by their first word.

For older archives without the `deleted` flag, the checker treats a popup as fading only if it exactly matches a tooltip the shell replaced within 600 ms before the sample, and reports an unsynchronised leave sample as INCONCLUSIVE rather than PASS or FAIL. Re-running the corrected checker on this archive gives `RESULT PASS 0 (1 inconclusive)`.

No further full physical cycle is required for this candidate. The corrected script will produce a synchronised leave sample on its next use.
