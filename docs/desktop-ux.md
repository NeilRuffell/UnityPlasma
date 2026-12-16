# Desktop interaction refinement — 16 December 2026

- Candidate branch: `codex/desktop-ux`
- Exact runtime: `3f3abf6db88d7ddd61da52ccae77af108d9900e1`
- Parent: `641a88a1c5268cabb67b7751575d5ea097730d8e` (functional desktop candidate); main remains `b93e5aae1055ba6564089366c2be7e1c86c5c4e5`.
- The earlier functional desktop passed its scoped operator gate but was subsequently rejected for interaction quality, including unnecessary naming and transfer prompts. It is superseded, not merged. Prior evidence remains valid for the older revision only.

## Architecture and interaction

Reviewed KDE Plasma Desktop v6.7.5 (`43f55fff3480c6eb5f60133f045bfc74b9c67d84`), in particular the Folder View plugin CMake, FolderModel and containment QML, and KIO v6.29.0 (`15c259aa513f168cdfacd486a121b68340bfdd2d`). Folder View is not an independent desktop component: it links PlasmaQuick and Plasma Activities and imports containment-specific QML. Reusing that containment would violate the standalone requirement; FolderModel also uses KIO paste, which alone does not guarantee automatic duplicate naming.

The shell now uses KDirModel with its KDirLister, icon roles and asynchronous native KIO image previews, KDesktopFile for trusted application labels, KFileUtils for duplicate-name suggestions, native KIO rename dialog (including multiple items), KFileItemActions and service menus, KPropertiesDialog, KNewFileMenu, KFileItemListProperties, KUrlMimeData (including Wayland portal clipboard export), OpenUrlJob, copy/drop/paste/trash jobs, and FileUndoManager. Native error/conflict and executable-trust handling are retained. No new process, Plasma runtime or forced appearance configuration. KF6Config is explicitly linked to the desktop fixture and runtime/probe.

Same-directory copy/paste and Duplicate choose unique names using KDE's native numbering (e.g. `alpha (1).txt`, `alpha (2).txt`); concurrent collisions auto-rename rather than overwrite. Same-directory cut/paste is a no-op. Real destination conflicts retain KIO's normal conflict dialogs. Routine quick transfers suppress the KIO fallback progress dialog; sustained jobs can show a native non-modal cancellable Qt progress dialog after 1.2 seconds, deferred while other dialogs are visible. This is not Plasma's notification-based job UI. Large concurrent duplicate jobs may each have progress. Large-transfer/cancellation behaviour is not independently qualified.

Qt Quick Controls uses the platform style, system icon/font/palette, transparent unselected icon tiles, selected/hover backgrounds, wrapped labels with contrast outline, icon size and preview controls, cut dimming, tooltips, configurable hidden files, column-first layout with natural name sorting, current selection and type-ahead, spatial navigation, live rubber-band and relative multi-icon repositioning. A stable incremental model avoids unnecessary delegate recreation. Positions and desktop-only view preferences persist. Native single/double click activation is respected. Wallpaper and shell tint paths were not changed. Preview support is currently image-only, dependent on installed KIO preview plugins and native size policy.

## Cloud qualification

- Exact source linked incrementally into both release and probe against the retained Kubuntu 26.10 libraries (Qt 6.11.2, KIO 6.29.0). Dynamic dependency list contained no Plasma runtime library or missing dependency.
- Final disposable desktop fixture: 39/39 at each of DPR 1, 1.25, 1.5, 1.75 and 2 (195/195). Includes wallpaper load, model/file events, multiple selection, live band, keyboard navigation/type-ahead, context action presence, cut/copy flags, repeated native auto-named copy and recursive directory duplicate, original preservation, cut no-op, hidden-file toggle, geometry, persistence and native external paste. Five rendered captures produced; inspected the DPR 1 capture and corrected opaque unselected tiles. No claim of exact Unity historical styling.
- Cloud executor cannot bind private D-Bus sockets; fixture used an intentionally absent D-Bus address, not the user's bus. Native nested Wayland could not be run here (no nested KWin/private bus); real Wayland clipboard, drag/drop, executable trust, native click preference, long transfer, multi-monitor and overall interaction acceptance remain physical gates. No unrelated launcher or panel milestones reopened.

## Physical gate

Run from the active UnityQt session:

```bash
git fetch origin codex/desktop-ux && git checkout --detach 3f3abf6db88d7ddd61da52ccae77af108d9900e1 && bash qualify-standalone-desktop-ux.sh
```

The script runs the five-scale fixture, includes disposable screenshots and the existing guarded update ZIP, checks exact deployed revision, then makes uniquely named test items only. It records four independent operator answers, checks the original/two numbered copies, and preserves the existing user's files. Output: `~/unityplasma-standalone-desktop-ux-XXXXXXXX.zip`. Physical status pending; do not merge without satisfactory physical evidence and explicit authorization. Future polish should address any concrete operator defects rather than assuming that test counts establish subjective quality.
