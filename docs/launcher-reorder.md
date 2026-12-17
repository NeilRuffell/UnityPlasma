# Launcher icon reordering (Unity 7 animated drag)

Candidate branch `claude/project-thread-j8v93b`, not merged. Shell-only change: `update-standalone.sh`, no login maintenance, no re-login.

## Reference and sources

The request referred to a recording of genuine Unity 7, but no recording reached this work. The reference is the upstream source of the version the project already pins:

| Source | Version | SHA256 |
|---|---|---|
| `unity_7.4.5+16.04.20190312.orig.tar.gz` (archive.ubuntu.com, hash matches the `.dsc`) | 7.4.5 | `8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150` |
| `libnux-4.0-dev_4.0.8+16.04.20180622.2-0ubuntu1_amd64.deb` (headers) | nux 4.0.8 | `e7d09b9a4fa67c18f211a0f637ad77a5428ee9dee7877ec39d7b262e24d6031a` |
| `kf6-qqc2-desktop-style_6.29.0.orig.tar.xz` (Kubuntu 26.10 package version) | 6.29.0 | `dfb815380b4297c28ef9e4bc8e3ab350b6fbf7b78e0677c3e2e3d4ca319ae336` |
| `kf6-kirigami_6.29.0.orig.tar.xz` | 6.29.0 | `ec5943b4d7efdc18c506ea0db543acdcd5313452615c66d72a1d5ff8d428296a` |
| qtdeclarative `v6.11.2` `qquickdrag.cpp`, `qquickitemgrabresult.cpp` (github.com/qt) | 6.11.2 | read only |

Unity 7.4.5 `launcher/Launcher.cpp`:

| Behaviour | Upstream | Here |
|---|---|---|
| Drag start: movement | `MOUSE_DEADZONE = 15` on either axis (`RecvMouseDrag`) | 15 px on either axis (previously 8 px radius) |
| Drag start: hold | `START_DRAGICON_DURATION = 250` ms timer from `MouseDownLogic` | 250 ms hold starts the drag |
| Neighbours move to the new slot | `Quirk::CENTER_SAVED`, `ANIM_DURATION = 200` ms; `LauncherModel` reorders live and every moved icon interpolates from its saved centre | 200 ms `Translate` per tile |
| Easing | `nux::animation::AnimateValue` default `EasingCurve(Type::Linear)` (`NuxCore/EasingCurve.h`) | `Easing.Linear` |
| Dragged icon outside the launcher | `MouseBeyondDragThreshold`: x > launcher width + icon_size/2; `drag_icon_animation_` shrinks its slot over `ANIM_DURATION_SHORT = 125` ms (`size_modifier`), closing the gap | Gap closes/reopens over 125 ms linear when the drag leaves/enters the launcher surface |
| Dragged icon itself | `LauncherDragWindow`, its own window, follows the pointer; the slot is not drawn (`arg.skip`) | Wayland drag-and-drop icon surface; the tile is hidden |
| Drop | `EndIconDrag`: order already live in the model, `Stick`/save; drag window animates into the slot (`QUICK_ANIMATION_SPEED 0.3` per 15 ms tick, at least 5 px: an ease-out) | One `pinDropRequested` write; the tile settles from the drop point with `Easing.OutQuad` over 125 ms |
| Cancel | `drag_cancel_request` (Escape, keyboard grabbed by the drag window) reorders back to the original neighbour | Escape (compositor drag cancel) or release anywhere but the launcher restores the original order |
| Reduced animation | `low_gfx` sets these durations to 0 | Not applied: fixed Unity durations (operator direction, 17 December) |
| Automatic scroll | `SCROLL_AREA_HEIGHT = 24` | Unchanged existing 24 px band; timer now runs only inside the band |

## Design

`containments/launcher/contents/ui/LauncherSurface.qml` keeps the existing Column, Repeater delegates, 59 px pitch, drag start, destination calculation, automatic scrolling and `pinDropRequested` persistence.

- **Temporary position vs persistent order.** `customPinRows` and `availablePins` never change during a drag. Each tile has two `Translate` transforms. One holds the removal of the dragged row and the insertion gap at `dragTarget`, with a 200 ms Behavior. The other collapses that gap while the drag is outside the launcher, with a 125 ms Behavior. Running-application tiles below the pins move up one pitch when the drag is outside. Transforms do not affect Column layout.
- **Stable logical coordinates.** The insertion slot is `round((centerY − firstSlotCenter()) / 59)`. `firstSlotCenter()` maps the Column origin, which carries the scroll position but no delegate transforms, never an animated tile. A mutation test that uses the first tile's animated position is detected.
- **Dragged icon outside the launcher.** The tile is grabbed once with `grabToImage`, at the window's device pixel ratio; Qt sets the image's ratio. The grab starts a Qt Quick `Drag.Automatic` drag carrying only `application/x-unityqt-launcher-pin`. Qt Wayland gives it to KWin as the `wl_data_device` drag icon, so the compositor moves it with the pointer anywhere, without clipping and without a client frame per motion. A `DropArea` with that key covers the launcher. Its enter, move and leave drive the gap, and its drop commits. No other client accepts the private type: desktop and Trash drop areas require file URLs. KWin remains the compositor; there is no KWin effect.
- **Drop.** At the drop, one `movePinTo`/`savePins` write runs. The gap stays until the new order arrives, which is one model rebuild, as before. Then the offsets are cleared without animation and the dropped tile settles from the drop point. A pin missing from the catalog keeps its persistent position: `pinIndexForTarget` maps the visible slot to the `pinIds` index. If no new order arrives within 1 s, the gap is released and the evidence records `drop-timeout`.
- **Durations.** Fixed at Unity's values: 200 ms slide, 125 ms gap close and settle. The first candidate scaled them with `Kirigami.Units.longDuration`, which is KDE's animation speed; the operator directed its removal after physical acceptance. KDE's global speed therefore does not affect this feature.
- **Performance.** During pointer movement nothing changes unless the slot changes: no model rebuild, no configuration write, no new delegates or textures. Animations are stopped Behaviors once settled. The scroll timer runs only in the edge band. The one image grab is per drag.

Evidence lines (journal): `UNITYQT_LAUNCHER_DRAG` is written once per state change: start, slot change, leave or enter, drop or cancel. It is never written per motion. `UNITYQT_LAUNCHER_DRAG_FRAMES` is written per drag. It records:
- frames, and the longest gap between frames;
- frames in the final second after the last animation could end (`settledFrames`);
- how many of those frames had a reorder animation still running (`settledAnimatingFrames`), read directly from each tile's animations;
- tiles still animating at the end (`animatingTiles`);
- other launcher changes in that second (`settledOtherChanges`: windows/markers, hover, pin rows, Dash, background).

A defect is a running animation, not a frame alone. The window counts every redraw of the launcher, including legitimate ones such as a running marker changing when the operator focuses the terminal. The frame counter and change watcher are connected only during a drag and its settle window.

## Deviations

- No recording was available. Timing and behaviour follow source, not a matched capture; no fidelity claim.
- KDE's animation speed setting does not apply, including Instant. Unity's `low_gfx` mode is not reproduced.
- Unity's drag-out threshold is 24 px beyond the launcher edge. Here the gap closes when the pointer leaves the launcher surface, because the launcher only receives drag positions over its own surface.
- Unity starts a launcher scroll (`ACTION_DRAG_LAUNCHER`) when the first movement is vertical. Here any 15 px movement starts the icon drag, as before; scrolling remains wheel and edge-scroll.
- At the drop, Qt removes the compositor drag icon immediately. The settle is the launcher tile animating from the drop point, not a separate window flying back. After a cancel outside the launcher, the tile reappears in its slot as the gap reopens; no fly-back from the desktop.
- During the drag, KWin shows its drag-and-drop cursor (for example "not allowed" over the desktop), not Unity's plain pointer.
- Dropping a pin on Trash does not unpin it (Unity `remove_request`); out of scope for this change.

## Results of the first candidate (cloud, 17 December 2026)

No physical result yet.

- **Offscreen fixture** `tools/cloud-verify/run-launcher-reorder-test.sh` (`tests/launcher-reorder-test.cpp`) ran on the Kubuntu 26.10 Qt 6.11.2 / Kirigami 6.29 runtime. It passed 49/49 checks at each of QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2. It also detected 7/7 mutations: no animation, animated-coordinate slot calculation, no gap close, Unity deadzone removed, animation speed ignored, hidden-pin index mapping removed, and scroll timer always running. It covers:
  - the 14/15 px deadzone and 250 ms hold;
  - clicks still launching;
  - a gap that animates rather than jumps;
  - continuous motion through rapid direction changes;
  - first and last slots;
  - leaving and re-entering;
  - drop persistence, one write per drop and none during motion;
  - delegates reused during the drag;
  - cancel inside and outside;
  - zero frames once settled;
  - animation durations of 1, 200 and 400 ms;
  - automatic scrolling and the scroll timer stopping;
  - window-level drag events with the pin type.
- **Nested KWin 6.7.5** `tools/cloud-verify/nested-launcher-reorder.sh`: the real launcher QML in a 64 px layer-shell surface, a private bus, and fake input only on the private socket. Result 9/9 with the real Wayland drag:
  - drag 1: 14 slot changes, leave, re-enter and drop;
  - Escape over the desktop cancels;
  - release on the desktop cancels;
  - a 250 ms hold then a drop at the first slot;
  - final order `e,a,missing,c,d,b` with exactly 2 writes;
  - 0 settled frames after each drag;
  - 0 frames while idle.
- **Baseline (main `03f00b0`) vs candidate**, identical injected input, software Qt Quick renderer, fixture process CPU:

  | Segment | Baseline frames / CPU | Candidate frames / CPU |
  |---|---|---|
  | Idle 3 s, before | 0 / 0.1 ms | 0 / 0.1 ms |
  | Drag, 4 sweeps, leave, re-enter, drop (≈5.4 s) | 21 / 105 ms | 197 / 211 ms |
  | Drag, Escape | 6 / 23 ms | 44 / 49 ms |
  | Drag, release outside | 6 / 21 ms | 44 / 45 ms |
  | Hold, drag, drop | 7 / 26 ms | 51 / 54 ms |
  | Idle 3 s, after | 0 / 0.1 ms | 0 / 0.5 ms |

  The candidate draws the animation frames the baseline did not have, about 2 % of one core more during an active drag with software rendering. Idle is unchanged: no frames, and CPU within measurement noise. This is a nested, software-rendered measurement. The host measures the real shell.
- **Regressions:** the launcher desktop isolation fixture passed at all five scales, with mutations 5/5. The launcher popups fixture passed 88/88 at all five scales, plus its static checks. It ran before two final edits: an `objectName` on the flickable and scroll timer, and the frame-evidence settle window.

The nested binary (`tests/launcher-reorder-nested.cpp`) and the drag driver are built only by the cloud harness; see `tools/cloud-verify/README.md`.

## Physical acceptance and corrections (17 December 2026)

The operator accepted the physical drag behaviour and appearance. The operator's report had two outstanding items:
- **Baseline CPU comparison missing.** Accepted as inconclusive and not repeated.
- **Archive findings, from the operator's independent analysis.** All five fixture runs passed. All accepted drag interactions passed. The pin order was restored, and idle CPU stayed stable at 0.35 %.
- **Settled-frame check failed.** The previous checker counted 1–24 settled frames on some drags without recording whether reorder animations were still active. Some larger counts coincided with other launcher activity, including desktop and window-state updates. The source of every extra frame cannot be established from that archive. **Recorded as inconclusive, not a confirmed runtime defect.** The archive was not available to this review. The first candidate's evidence counted every launcher frame in the settle window, with no attribution: a frame from a legitimate change, such as the terminal becoming active and moving a running marker, could not be told apart from a lingering animation. The tooling now measures running reorder animations on the tiles directly and records other launcher changes in that window. Its checker:
  - fails only on a running animation;
  - reports unattributed frames as inconclusive;
  - treats older archives' settled frames as inconclusive.

  In the cloud, every drag ended with 0 animating tiles and 0 settled frames: offscreen at five scales, and nested KWin over 4 drags, Escape and release-outside included.

Corrections on the branch:
- The durations are Unity's fixed 200/125 ms; the KDE speed integration is removed.
- Tiles report their animation state.
- The evidence attributes settled frames.
- The tests, checker and qualification script are updated; the speed steps are removed.

Cloud evidence after the corrections:
- Offscreen fixture: 46/46 at each of DPR 1, 1.25, 1.5, 1.75 and 2. Mutations: 8/8 detected, including "wrong duration" and "animation never stops".
- Nested KWin 6.7.5: 10/10.

No other runtime behaviour changed. With the accepted durations, the runtime differs only in the removed speed scaling, so no repeat physical test is required.

## Physical qualification

From the UnityQt session (shell-only, no logout):

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin claude/project-thread-j8v93b && git checkout claude/project-thread-j8v93b && git pull --ff-only && bash qualify-standalone-launcher-reorder.sh
```

The script:
1. While the installed shell is still the baseline, measures its idle CPU (20 s) and its CPU during two operator drags. Then it runs `update-standalone.sh`, which asks for sudo, and keeps that update's evidence.
2. Builds and runs the offscreen fixture at five scales.
3. Measures candidate idle CPU, then guides seven short steps, waiting for the shell's own journal markers:
   - drags with direction changes;
   - first and last slots;
   - leave and re-enter, then release outside;
   - Escape;
   - optional second monitor or scrolling launcher.
4. Measures idle CPU again, asks nine questions and writes `~/unityplasma-standalone-launcher-reorder-XXXXXXXX.zip`. `tools/check-launcher-reorder.py --physical` checks it.

The drags end with the original pin order. If an answer shows a different order, the checker reports it.
