# Launcher Trash state and quicklist — physically accepted, merged into main (PR #6), 17 December 2026

Branch `claude/launcher-trash-state`. Shell-only change (no re-login).

## Historical reference (Unity 7.4.5+16.04.20190312, orig.tar.gz SHA256 8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150)
`launcher/TrashLauncherIcon.cpp` and `tests/test_trash_launcher_icon.cpp`:
- tooltip "Trash"; icon `user-trash` when empty, otherwise the GIO icon (`user-trash-full`);
- quicklist: a single "Empty Trash…" row, always visible, enabled only when non-empty, with no identity row;
- left click: `OpenTrash` (trash: in the file manager); Empty Trash: Nautilus `EmptyTrashWithTimestamp`, which shows Nautilus' confirmation.
- Launchpad bug 1445595 (emptying opened a file manager window) is not reproduced.

## KDE integration (KF 6.29, Plasma 6.7 Trash applet as reference)
- `standalone/trash-state.*`: `KCoreDirLister` on `trash:/` (hidden entries counted). The KIO trash worker merges the Trash directories of all mounted volumes, and KDirNotify drives updates, with no polling.
- Empty Trash: `KIO::DeleteOrTrashJob(EmptyTrash, DefaultConfirmation)` with KIO's default job UI delegate. It uses KDE's confirmation preference (`kiorc` ConfirmEmptyTrash) and dialog, and KIO error dialogs. A second request is refused while a job (confirmation or deletion) runs, and the row is disabled meanwhile. No file manager is launched.
- Launcher tile: the existing neutral Trash tile art without its baked icon (`tile-trash-shell.png` from `launcher-art`), with a `Kirigami.Icon` drawing `user-trash`/`user-trash-full` from the active theme and the existing shine. The geometry is unchanged. The fixture art is kept until the first listing completes.
- Quicklist: `buildTrashQuicklist`, rendered by the existing Unity quicklist renderer.

## Deviations and limitations
- Unity's file-manager window rows and Quit for Trash windows are omitted: KDE has no public per-window location API comparable to Nautilus'.
- Trash changes made by non-KIO (GIO) applications are not announced by KDirNotify. They appear at the next KIO notification. Plasma's applet has the same limitation.
- Second-volume Trash: by KIO design only. KIO refuses a Trash on tmpfs `/tmp`, and no user-writable second volume exists on the host. `UNITYQT_TRASH_TOPDIR` enables the test step when one is available.
- Labels are English literals, as the other quicklist labels are.

## Automated results (host, 17 December 2026)
`bash qualify-standalone-launcher-trash.sh`: exit 0.
- Isolated KIO backend: PASS. It covers empty and full startup, both transitions, removal of one of several items, an external kioclient process, cancel, accept, the no-confirmation preference, the KIO error 115 dialog, repeat refusal, and no window left open.
- Launcher fixtures PASS at 1, 1.25, 1.5, 1.75 and 2 DPR: popups including the Trash section and theme icon resolution, reorder, desktop isolation, workspace scroll.
- The real Trash was not touched.

## Physical acceptance

Physically accepted by the operator on 17 December 2026 at `1324d02` (single monitor; guarded shell-only update). Live journal: startup `ready full 45`, Empty Trash cancelled, then accepted and finished, `ready empty 0`, no listing errors (`qualify-standalone-launcher-trash.sh --live` PASS). Merged into main with operator approval (PR #6).
