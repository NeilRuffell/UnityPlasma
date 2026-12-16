# Desktop interaction refinement — 16 December 2026

- Candidate branch: `codex/desktop-ux`
- First UX runtime: `3f3abf6db88d7ddd61da52ccae77af108d9900e1`
- Adaptive-label/Trash refinement runtime: `a9edd20fd117160d5fb9673c2e70636d2df0eb29`
- Inline rename/bounds runtime: `08ceb310341fda5dd541a53644db6f448869e8f8`
- Accepted multiline editor runtime: `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9`
- Parent: `641a88a1c5268cabb67b7751575d5ea097730d8e` (functional desktop candidate); base main was `b93e5aae1055ba6564089366c2be7e1c86c5c4e5`.
- The earlier functional desktop passed its scoped operator gate but was subsequently rejected for interaction quality, including unnecessary naming and transfer prompts. It is superseded, not merged. Prior evidence remains valid for the older revision only.

**Final status:** Integrated into main with explicit operator authorization. Runtime unchanged from the accepted revision; see [final physical acceptance](#final-physical-acceptance-and-integration) below. Previous trial instructions and results are historical.

## Architecture and interaction

Reviewed KDE Plasma Desktop v6.7.5 (`43f55fff3480c6eb5f60133f045bfc74b9c67d84`), in particular the Folder View plugin CMake, FolderModel and containment QML, and KIO v6.29.0 (`15c259aa513f168cdfacd486a121b68340bfdd2d`). Folder View is not an independent desktop component: it links PlasmaQuick and Plasma Activities and imports containment-specific QML. Reusing that containment would violate the standalone requirement; FolderModel also uses KIO paste, which alone does not guarantee automatic duplicate naming.

The shell now uses KDirModel with its KDirLister, icon roles and asynchronous native KIO image previews, KDesktopFile for trusted application labels, KFileUtils for duplicate-name suggestions, native KIO rename dialog (including multiple items), KFileItemActions and service menus, KPropertiesDialog, KNewFileMenu, KFileItemListProperties, KUrlMimeData (including Wayland portal clipboard export), OpenUrlJob, copy/drop/paste/trash jobs, and FileUndoManager. Native error/conflict and executable-trust handling are retained. No new process, Plasma runtime or forced appearance configuration. KF6Config is explicitly linked to the desktop fixture and runtime/probe.

Same-directory copy/paste and Duplicate choose unique names using KDE's native numbering (e.g. `alpha (1).txt`, `alpha (2).txt`); concurrent collisions auto-rename rather than overwrite. Same-directory cut/paste is a no-op. Real destination conflicts retain KIO's normal conflict dialogs. Routine quick transfers suppress the KIO fallback progress dialog; sustained jobs can show a native non-modal cancellable Qt progress dialog after 1.2 seconds, deferred while other dialogs are visible. This is not Plasma's notification-based job UI. Large concurrent duplicate jobs may each have progress. Large-transfer/cancellation behaviour is not independently qualified.

Qt Quick Controls uses the platform style, system icon/font/palette, transparent unselected icon tiles, selected/hover backgrounds, wrapped labels with contrast outline, icon size and preview controls, cut dimming, tooltips, configurable hidden files, column-first layout with natural name sorting, current selection and type-ahead, spatial navigation, live rubber-band and relative multi-icon repositioning. A stable incremental model avoids unnecessary delegate recreation. Positions and desktop-only view preferences persist. Native single/double click activation is respected. Wallpaper and shell tint paths were not changed. Preview support is currently image-only, dependent on installed KIO preview plugins and native size policy.

## First UX runtime cloud qualification

- Exact source linked incrementally into both release and probe against the retained Kubuntu 26.10 libraries (Qt 6.11.2, KIO 6.29.0). Dynamic dependency list contained no Plasma runtime library or missing dependency.
- Final disposable desktop fixture: 39/39 at each of DPR 1, 1.25, 1.5, 1.75 and 2 (195/195). Includes wallpaper load, model/file events, multiple selection, live band, keyboard navigation/type-ahead, context action presence, cut/copy flags, repeated native auto-named copy and recursive directory duplicate, original preservation, cut no-op, hidden-file toggle, geometry, persistence and native external paste. Five rendered captures produced; inspected the DPR 1 capture and corrected opaque unselected tiles. No claim of exact Unity historical styling.
- Cloud executor cannot bind private D-Bus sockets; fixture used an intentionally absent D-Bus address, not the user's bus. Native nested Wayland could not be run here (no nested KWin/private bus); real Wayland clipboard, drag/drop, executable trust, native click preference, long transfer, multi-monitor and overall interaction acceptance remain physical gates. No unrelated launcher or panel milestones reopened.

## First UX runtime physical gate

Run from the active UnityQt session:

```bash
git fetch origin codex/desktop-ux && git checkout --detach 3f3abf6db88d7ddd61da52ccae77af108d9900e1 && bash qualify-standalone-desktop-ux.sh
```

The script runs the five-scale fixture, includes disposable screenshots and the existing guarded update ZIP, checks exact deployed revision, then makes uniquely named test items only. It records four independent operator answers, checks the original/two numbered copies, and preserves the existing user's files. Output: `~/unityplasma-standalone-desktop-ux-XXXXXXXX.zip`. This first UX runtime was subsequently rejected (see physical review below). Do not merge without satisfactory physical evidence and explicit authorization. Future polish should address any concrete operator defects rather than assuming that test counts establish subjective quality.

## Physical review of first UX runtime

Archive `unityplasma-standalone-desktop-ux-mIOHq7C0.zip` (SHA-256
`1bd1cd38e2270335f38129c00da78745477dc094e9539ff0a296375bfb66e518`):
outer and guarded-update ZIP CRCs clean; exact runtime `3f3abf6db88d7ddd61da52ccae77af108d9900e1`.
Host fixture PASS 195/195 across all five scales, and guarded update exit 0
with unchanged KWin and ordinary-window identities. Overall evidence exit 1:
operator reported poorly rendered labels on different wallpapers and no
launcher Trash drop; native interactions and ordinary copy reported working.
The automatic check found original and copy (1) intact, but copy (2) absent.
The old script asked for Duplicate/Undo before measuring the two copies;
the cause of the absent copy is not established. The new script checks copies
before Duplicate/Undo. Reviewed all five fixture screenshots and both physical
wallpaper screenshots, which show truncation and prominent outlines.


## Adaptive-label and Trash refinement

Runtime `a9edd20fd117160d5fb9673c2e70636d2df0eb29`:
- The original palette foreground plus opposite outline produced hollow-looking labels. Native Qt Text now has solid foreground determined by the *local* cropped wallpaper sample, with a subtle raised-text shadow instead of an outline. A cached 128x128 sample and bounded reader reuse Qt image handling; this does not modify the wallpaper controller, stored preference or tint. Relative luminance chooses dark/white foreground. Selected text still uses native highlight palette. Mixed/complex photographic regions and actual style-dependent hover remain operator visual gates.
- Two lines of native-font filename text are allocated explicitly; long unbroken filenames wrap, with elision only after two lines. Cell height grows to fit; this can remap grid positions as the number of rows changes.
- Standalone primary launcher Trash accepts local file URL Move drops (including the desktop and Dolphin), with native highlight feedback, and calls the same validated, confirmed KIO Trash + native undo path as the desktop context menu. The source is not permanently deleted and remote/copy-only drops are rejected. Other outputs remain unqualified; the drop target is enabled where the desktop file backend exists. No launcher workspace logic or appearance artwork changed.
- Cloud: 43/43 desktop fixtures at each of five DPRs = 215/215, including both contrasting wallpapers, same-image regional contrast and two-line filenames. Inspected the dark/light captures at DPR 1.25. Launcher fixture 20/20 at each DPR = 100/100, including native local move dispatch to a mock, remote/copy-only rejection and unchanged workspace/pin regressions; existing five mutations detected. Both release/probe linked and no Plasma runtime dependency or unresolved dynamic dependency found. Cloud private D-Bus/nested KWin remains unavailable; actual launcher-to-KIO Trash and multi-output behaviour require physical evidence. No historical fidelity claim.
- Physical gate pending on the new runtime. Qualification now verifies both copy filenames before Undo and creates a unique disposable launcher Trash file, checking it leaves Desktop. No existing user files modified by the script.

Run in the active UnityQt session:

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin codex/desktop-ux && git switch --detach a9edd20fd117160d5fb9673c2e70636d2df0eb29 && bash qualify-standalone-desktop-ux.sh
```

Expected one `~/unityplasma-standalone-desktop-ux-XXXXXXXX.zip`. Main remains unchanged; no merge without operator acceptance and explicit authorization.


## Physical review of adaptive-label/Trash runtime

Archive `unityplasma-standalone-desktop-ux-QJqqTwlX(1).zip` (SHA-256
`35ad816f7e096628b60b4b22b64fa466195436c14453581eac9824b8395a2abc`):
CRC clean for outer and guarded-update ZIP, runtime `a9edd20fd117160d5fb9673c2e70636d2df0eb29`.
Host fixture 215/215; guarded update exit 0, unchanged KWin and window identities.
Reviewed all 15 fixture PNGs. Operator confirmed native interactions and polish,
and subsequently explicitly confirmed launcher Trash for single and multiple
files/folders. The outer check was nonetheless exit 1: neither exact numbered
copy of `UnityQt-test-nnrnBN1d.txt` existed at its checkpoint although operator
answered yes; specifically named launcher Trash fixture still existed although
operator answered yes; no item-menu log was collected. Those data establish a
mismatch between the named checks and observations, not the cause (wrong
fixture, operation on another file, or runtime failure cannot be distinguished).
Do not modify the working Trash path on this basis. The revised qualifier uses
short distinct names and unique payloads, checks copies before Undo, permits
one explicit named-fixture recheck if discrepant, and verifies the matching
Freedesktop Trash metadata and payload in the user's data or source-mount
Trash. Removed the irrelevant item/wallpaper-menu telemetry gate from the
focused test; guarded-update and exact runtime checks remain.

## Inline rename and bounded desktop grid

Runtime `08ceb310341fda5dd541a53644db6f448869e8f8`:
- Delayed unmodified click on an *already singly selected filename* shows a
  native Qt Quick TextField, selects basename (folder whole name), commits
  with Enter, cancels with Escape or loss of editor focus. First selection,
  icon body, modifiers, a second rapid click, drag, selection/page change
  and keyboard operations do not initiate rename. Explicit Return handling
  prevents a rename commit from subsequently opening the file. F2 and
  multi-item rename retain native KDE dialog. Validate names and existing
  targets, use KIO moveAs and native Rename undo/error handling; no silent overwrite.
- Grid uses actual logical output view geometry minus the same 64px launcher
  and 24px panel reservations. Full icon plus two-line label cells only;
  compact reachable pages when overflowing, with native Previous/Next
  controls, wheel and PageUp/PageDown. Page count derives from visible entry
  count, not arbitrary coordinates. The backend uses current capacity,
  remaps saved column/row positions when geometry changes, repairs duplicates
  and out-of-range positions, never creates a new page via dragging into
  an occupied edge, and refuses a group move if the whole group cannot fit.
  Smaller outputs may rearrange positions; the saved column count permits
  deterministic migration at restart. Files remain available via pages and
  the native Desktop folder. Extremely small output geometries below one
  complete filename/control row are not qualified; physical multi-output
  remains deferred.
- Cloud: 56/56 desktop fixture assertions at DPR 1, 1.25, 1.5, 1.75, 2 =
  280/280. Includes delayed rename, Escape/cancellation, native commit and
  rename back, previous selection/copy/cut/filesystem/persistence tests,
  full icon and filename bounds across every page at 350x270 with 20 extra
  disposable entries, 1600x1000 expansion, out-of-range drop rejection,
  and adaptive light/dark wallpaper. Captures inspected. Initial test found
  an Enter propagation defect; corrected and reran all five scales. Release and probe
  linked against recovered Kubuntu 26.10 Qt 6.11.2 / KIO 6.29.0 sysroot; no
  Plasma runtime dependency found. Nested private bus/KWin unavailable;
  rapid double-click opening and actual drag remain physical checks.
  Launcher code and native Trash are untouched; previous launcher regression
  evidence remains scoped to its exact earlier revision (not rerun here).

Run from active UnityQt:

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin codex/desktop-ux && git switch --detach 08ceb310341fda5dd541a53644db6f448869e8f8 && bash qualify-standalone-desktop-ux.sh
```

Expected `~/unityplasma-standalone-desktop-ux-XXXXXXXX.zip`. New physical
qualification pending; main untouched, no merge authorization.


## Physical review of inline rename/bounds runtime

Archive `unityplasma-standalone-desktop-ux-d5NH5KdC(1).zip` SHA-256
`72c53e9a4b6a600699ba483166b0e18270cc5b12ff5afc78664a3cbdf709cde4`:
outer and guarded-update CRCs clean, exact runtime
`08ceb310341fda5dd541a53644db6f448869e8f8`. Host fixture 280/280
and guarded update exit 0 (identical KWin and existing window identities).
Inspected all 15 fixture captures and the supplied desktop/Dolphin comparison.
Named rename and exact Trash metadata/payload both PASS; geometry and other
polish operator answers yes. Operator explicitly confirmed on 16 December:
selected filename click activates rename, double-click opens normally, Enter
commits and Escape cancels. Blank `rename-gestures` in the ZIP was an omitted
answer, **not a functional failure**; record it as operator-confirmed PASS.
All three previously reported functional defects are operator-confirmed
corrected (launcher Trash, click-to-rename gestures, bounds). Editor appearance
remains rejected: single-line input and large selected-cell background.
Do not repeat accepted launcher Trash or geometry physical gates for a
presentation-only change.

Outer archive exit remains 1; it cannot be rewritten as all checks PASS.
Despite yes answers for copy/Undo, both named-copy checkpoints found the
original `UQ-copy-5w1tdP.txt` and only `UQ-copy-5w1tdP (1).txt`, not two
copies. The evidence does not establish why. This is a distinct unresolved
exact-fixture discrepancy; do not infer a demonstrated duplicate/Undo runtime
defect or claim exact two-copy physical proof. The next focused script asks
that the first numbered copy complete before the second paste, and verifies
the unique payload again. No duplication/Undo, Trash or grid code changed.

## Native multiline rename editor refinement

Runtime `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9`: replaces the single-line Qt Quick TextField with
native TextArea within ScrollView, with a native Frame (normal theme frame,
not focused input bezel) over the editor palette base. Center-aligned
filename wraps and selects basename (whole folder name) using native theme
selection colours; the initial view shows the start of the wrapped name.
The editor is label-width and fits within the existing cell; long names
beyond the available two-line height are vertically scrollable rather than
expanding the grid or hiding neighbouring icons. Suppress only the edited
tile's selection/hover background; rest of the desktop unchanged. Preserve
native delayed-click, Enter/Escape, focus-loss, and KIO rename path. No forced
style, colours, fonts, widget dependency or new runtime dependency.

Final cloud fixture 63/63 at each of DPR 1, 1.25, 1.5, 1.75 and 2 = 315/315.
Added checks for native basename selection, suppressing icon-cell selection,
centered multiline wrapping, native framed scroll editor geometry, and
Escape preserving the file; repeat existing rename, copy/cut and bounds
regressions. Captured real editor at each scale and inspected DPR 1; the
native cloud palette differs from the operator's theme. Existing release
and probe executables unchanged (QML-only runtime change); rebuilt only
the desktop fixture. No nested or exact historical/physical theme match
claim. Physical gate is targeted editor appearance/gestures and outstanding
named-copy verification, with existing guarded shell update and one ZIP.

Run from the active session:

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin codex/desktop-ux && git switch --detach 86adfcc7a5b6e98488ed028933e8f700e8a1d6c9 && bash qualify-standalone-desktop-ux.sh
```

Expected `~/unityplasma-standalone-desktop-ux-XXXXXXXX.zip`. Main unchanged;
no merge until physical editor acceptance and explicit authorization.


## Final physical acceptance and integration

Runtime `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9`, single monitor.
Archive `unityplasma-standalone-desktop-ux-fATjEnER(1).zip`, SHA-256
`e122bb1b5b2614212d8379c0cea12655acac29c75681fd70ff107c8f4ca49ae2`;
archive and embedded guarded-update ZIP CRC clean.

- Host five-scale fixture: **315/315** (63 per scale), matching prior cloud
  results. Each scale independently observed the original and both numbered
  copies, including directory duplication. Rendered fixture captures show
  wrapping, native selection and bounded icon geometry; not a physical theme capture.
- Guarded update PASS: exact deployed revision, KWin and ordinary window
  identities preserved. Exact named rename PASS. Operator answers all yes:
  copies, editor appearance and rename gestures. The operator subsequently
  explicitly confirmed **all desktop functionality and visual appearance,
  including the second-copy operation**, and authorized integration without
  another physical test. Prior accepted Trash, icon arrangement, bounds,
  filename rendering, Undo, and delayed-click/Enter/Escape/double-click
  behaviour remain accepted.
- Raw outer archive exit **1**, unchanged. Initial and recheck listings
  found `UQ-copy-RhU89O.txt` and `UQ-copy-RhU89O (1).txt` with exact
  payloads, reporting one matching copy. The old checker sampled only
  `stem + "*"` names at a single instant per attempt and required exactly
  three matching entries including the original. This can miss differently
  named or delayed copies or reject additional copies. No full listing
  or copy-event trace is present, so the precise cause in this archive
  cannot be established. This is an inconclusive automated observation,
  not proof of either a defective runtime or two independently verified
  physical copies. The scoped gate is closed by explicit operator acceptance
  and independent passing fixtures; no runtime repair or new host cycle.
- Qualification-only correction: `tools/check-desktop-copy.py` snapshots
  pre-existing names privately, polls up to five seconds for at least two
  newly created regular files matching the unique exact payload regardless
  of name, excludes symlinks and pre-existing entries, and verifies the
  original remains intact. Insufficient matches are INCONCLUSIVE and keep
  the automated gate nonzero; original damage is a separate FAIL. No existing
  files are modified and no private baseline is archived. The disposable
  checker regression `python3 tools/test-desktop-copy.py` and script syntax
  check passed: alternate names, delayed/extra copies, exclusion of existing
  files/symlinks/wrong payload, incomplete observation, changed original.
  The corrected checker has not been rerun on the physical desktop.
- Companion `unityplasma-standalone-login-stage-BOagpWrT(1).zip`, SHA-256
  `b7d82939b0c4b5b3f1e2650bf704b1fe6718a059f901e3815f77e560ce79fefe`,
  CRC clean, exit 0, same revision, routing 9/9 and forbidden symbols empty.
  This is staging verification, not a new physical login qualification.

Integration is source-only (documentation and checker follow-up on the
already deployed runtime). No shell update, logout or KWin restart needed.
Physical multi-output/mixed DPI, explicitly exercised executable trust,
large-transfer/cancellation and broader session/release gates remain
deferred. No exact historical fidelity or production-readiness claim.
