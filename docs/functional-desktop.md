# Standalone functional desktop candidate — 16 December 2026

- Base: main at `b93e5aae1055ba6564089366c2be7e1c86c5c4e5`.
- Candidate branch: `codex/functional-desktop`.
- Exact runtime: `7fb823d5fa7e5ce926350ee72815915f07fcf02e`.
- Historical status: cloud and host fixtures passed; single-monitor physical operator gate and guarded update passed at this revision. Superseded by the [physically accepted desktop UX revision integrated into main](desktop-ux.md#final-physical-acceptance-and-integration). Nested Wayland and multi-output remain pending.

## Architecture

The existing full-output wallpaper QQuickView remains the desktop. Its primary-output instance owns one DesktopFiles controller; secondary outputs retain wallpaper and the previous wallpaper menu. The controller is destroyed/recreated with existing surface topology handling. No additional process or compositor, Plasma containment, panel/plugin change, stock config, login/registration change, or forced theme. On-demand keyboard interactivity is only applied to the primary icon-bearing surface; no keyboard focus on show. Primary-output-only icon policy avoids duplicating entries and positions across monitors; physical multi-output policy/qualification remains deferred.

KDE Frameworks 6.29 KDirLister/KFileItem provide native directory listing, MIME/icon metadata and notifications; a coalesced Qt filesystem watcher explicitly refreshes the local directory on changes (the cloud no-D-Bus fixture exposed stale removal/move records without this). Directory is Qt's XDG DesktopLocation, not a hardcoded home subdirectory. QIcon::fromTheme plus native QStyle fallback, Qt Quick Controls Label/SystemPalette, and native QWidget QMenu keep appearance user-owned.

DesktopFiles uses a row/column slot layout within the existing 64-logical-pixel launcher and 24-logical-pixel top-panel reservations; excess rows scroll. Non-overlapping positions are saved in UnityQt-only `unityqt-desktop-icons.ini` and restored after surface recreation. Selection, Ctrl/Shift multiple selection, rubber-band selection, pointer drag/reposition, sorting and keyboard commands are implemented. Positions represent slots rather than output pixels; the grid reflows if output width changes. Group drags compact the selected items into free slots rather than preserving arbitrary relative offsets.

KIO OpenUrlJob + widget UI delegate handles native default-app dispatch, executable prompts/desktop shortcut authorization; no Exec parsing or permission bypass. KIO paste/drop/copy/move, KFileItemActions (Open With), KPropertiesDialog, KNewFileMenu (available KDE templates) and native dialogs implement file operations. Trash is explicitly confirmed then uses KIO::trash only, never DeleteOrTrashJob's permanent-delete fallback. Rename rejects existing names and KIO owns conflict resolution; no overwrite flags. Standard URL-list clipboard and KDE cut marker are shared with Dolphin. KIO native drop jobs own copy/move/link prompts for external drops and folder targets.

Build adds KF6::KIOWidgets, KF6::KIOFileWidgets and KF6::GuiAddons using existing libkf6kio-dev and associated development dependencies. The cloud compiled against Qt 6.11.2, KIO 6.29.0, LayerShellQt 6.7.5 packages. No installer change.

## Verification

- Release and isolated probe compiled/linked in extracted Kubuntu 26.10 sysroot. Final incremental desktop controller rebuild and both links passed. Release dynamic loader dependency enumeration had no Plasma libraries or unresolved entries.
- Real StandaloneDesktop.qml plus DesktopFiles disposable offscreen fixture: **100/100** (20 checks each at 1, 1.25, 1.5, 1.75 and 2). Initial files/folders, mouse single/Ctrl selection, selection rectangle calculation, clipboard cut/copy format, native context menu actions, KIO clipboard paste copies, external create/rename/move/remove, nonoverlapping reposition, position persistence/view recreation, usable area width and wallpaper readiness.
- Initial no-bus fixture failed external move/removal and emitted missing-theme image warnings. The watcher and native icon fallback corrected these; all final fixture runs passed.
- Executor rejected new D-Bus daemon sockets (Operation not permitted). Tests therefore ran with an intentionally nonexistent session bus, not the host bus. KIO clipboard copy worked with its local worker; job-view D-Bus warning expected. Nested KWin, actual compositor drag/drop, app launch/trust prompts, native Trash/rename/properties/templates and physical keyboard focus were not qualified in cloud. No claim of historical visual equivalence.
- The guarded updater and its stock/KWin/window continuity guards are unmodified; physical script runs real host fixture before guarded update, bundles its ZIP, and collects operator/menu evidence. Multi-monitor, mixed DPI, hotplug, and the longer release gates remain open.

## Physical handoff

Run from existing UnityQt session with clean working tree and close shell-owned dialogs first:

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin codex/functional-desktop && git switch --detach 7fb823d5fa7e5ce926350ee72815915f07fcf02e && bash qualify-standalone-functional-desktop.sh
```

Expected one `unityplasma-standalone-functional-desktop-*.zip` in HOME, containing the guarded-update ZIP when reached. The script first qualifies using disposable private directories and only then invokes the established guarded shell-only updater. It creates two uniquely named NEW test items on the actual XDG Desktop for the operator to exercise, never modifies/deletes existing user files, and leaves cleanup of test items to the operator. Physical pass requires successful fixture, update and explicit operator report. Do not merge until evidence is reviewed and operator approves. No logout, reboot or KWin restart is planned.


## Physical results — 16 December 2026

Evidence: `unityplasma-standalone-functional-desktop-E3C8TTII.zip` (15 entries, SHA-256 `c2173f77bdccdc6d71cdf0a382d838aee15a0227dd1a0e8e6a2bf8b33d1e5d06`, CRC clean); embedded guarded-update ZIP (14 entries, CRC clean). Runtime `7fb823d5fa7e5ce926350ee72815915f07fcf02e`; 265-file payload manifest revision digest independently matches. Kubuntu host KWin 6.7.5, Qt 6.11.2, KIO 6.29.0. No PNGs in this archive.

- Host build and all five offscreen scales: **100/100** (20 per scale); outer and inner exit 0. Private fixture bus lacks kuiserver and offscreen plugin lacks raise/keyboard grab; tests still passed.
- Physical single output eDP-2, 1707×1067 logical, DPR 2. Operator answered `yes` to all three groups (desktop display/selection/reposition/open; item menu operations; desktop menu, clearance and wallpaper). Logs show desktop readiness, two item menus, six desktop menus, no position-save failure.
- Guarded shell-only update: previous shell PID 72965 → 88256; KWin PID 51244 and D-Bus owner unchanged. All seven existing ordinary-window IDs and PIDs identical. Runtime ready with native actions true. No login maintenance or compositor restart.
- Operator confirmation is grouped, not independent telemetry for each operation. The test allowed cut/paste OR Dolphin drag/drop; it did not explicitly exercise untrusted .desktop execution or a second shell update after physically moving icons. Those cases, physical multi-output, historical fidelity, nested Wayland and longer release gates stay outstanding. Native icon-theme lookup reported an unavailable configured theme; no theme override was applied.

No failed gate requires a runtime patch. No merge, additional build or host command needed pending explicit authorization.
