# Evidence index — 16 December 2026

[Current status and per-revision archive hashes](status.md) is authoritative. Historical records listed below retain their original scope, results, failures and provenance; no historical checkpoint was altered to imply newer results.

## Superseded desktop development checkpoints

| Area | Branch | Evidence status |
|---|---|---|
| Desktop UX rename/bounds refinement | codex/desktop-ux | `08ceb310341fda5dd541a53644db6f448869e8f8`; host 280/280, guarded update and named rename/Trash PASS; gestures explicitly operator PASS (blank answer omitted); bounds operator PASS. Outer ZIP exit 1: second exact copy absent; editor appearance rejected. `unityplasma-standalone-desktop-ux-d5NH5KdC(1).zip`. |
| Adaptive-label/Trash runtime | codex/desktop-ux | `a9edd20fd117160d5fb9673c2e70636d2df0eb29`; desktop cloud/host 215/215 and guarded update PASS; operator confirmed single/multi Trash; outer gate FAIL due named fixture mismatch. `unityplasma-standalone-desktop-ux-QJqqTwlX(1).zip`. |
| First UX runtime (superseded) | codex/desktop-ux | `3f3abf6db88d7ddd61da52ccae77af108d9900e1`; host fixtures 195/195 and guarded update PASS, outer gate FAIL: label/Trash-drop defects and second copy absent at ambiguous post-Undo checkpoint. `unityplasma-standalone-desktop-ux-mIOHq7C0.zip`. |
| Superseded functional desktop icons/file management | codex/functional-desktop | Runtime `7fb823d5fa7e5ce926350ee72815915f07fcf02e`; cloud/host fixtures 100/100 each; physical operator gate PASS, guarded update PASS; `unityplasma-standalone-functional-desktop-E3C8TTII.zip`. Nested Wayland and multi-output pending; superseded following operator UX feedback. [Details](functional-desktop.md) |

## Cloud-only candidates

| Area | Branch | Evidence status |
|---|---|---|
| Persistent global menu and application name | PR #4, `e93c5b1` | Physically accepted 17 December 2026 (operator report: panel layout, application-name qualification and Plasma libtaskmanager parity PASS; live update and login stage PASS). Offscreen `run-application-identity-test.sh` 43/43 with case-by-case parity against libtaskmanager 6.7.5; `build-shell.sh` linked; `run-menu-layout-test.sh` 28/28 at each of DPR 1–2 (staged artwork); host archive `unityplasma-standalone-panel-menu-1PzuMkmn.zip` at `d96da19` failed one 1.75 assertion (assertion defect, fixed); `run-drag-test.sh` PASS at DPR 1–2; `run-icon-test.sh` PASS at 1, 1.5, 2. [Details](persistent-global-menu.md) |
| Plasma application actions in quicklists | PR #3, `d30fd04` | Cloud fixture 78/78 at five scales; popups 88/88; release link PASS. Physical qualification at `d30fd041b8c2164832596ca2860f6fd963773dfa` (16 December 2026 local): `unityplasma-standalone-application-actions-zOoqR68L.zip` reports PASS 0 (8 skipped), five host fixture scales passing, valid current activity and saved state, loaded tracker, Kate Recent Files displayed and two activation markers; operator confirmed successful opening. Earlier physical logs confirmed Dolphin new-window and Places activation and Chrome desktop actions. Media and Mute were not physically qualified; host fixture audio skipped (no private sound server), while cloud audio fixture passed as reported. Ark Recent Files was not individually retested. Operator authorized merge. [Details](application-actions.md) |
| Launcher tooltips and quicklists; indicator/tray tooltip removal | claude/project-thread-71o2ky | Offscreen `run-launcher-popups-test.sh` 88/88 at each of DPR 1–2 plus static checks; `run-launcher-desktop-test.sh` PASS with 5/5 mutations; nested KWin `nested-launcher-popups.sh` 45/45 (scales 1 and 1.5). Physical `unityplasma-standalone-launcher-popups-aGzEhBhh.zip` at `c6f5d3c`: host fixture 5/5 scales, operator accepted; archive exit 1 (5 checker failures, reconciled as tooling defects); corrected checker gives PASS 0 with 1 inconclusive. [Details](launcher-popups.md#physical-results--16-december-2026) |

## Current physical checkpoints

| Area | Revision | Evidence status |
|---|---|---|
| Functional desktop and native multiline editor | 86adfcc7a5b6e98488ed028933e8f700e8a1d6c9; in main | `unityplasma-standalone-desktop-ux-fATjEnER(1).zip`: host 315/315, guarded update and named rename PASS; operator accepts all functionality, appearance and second copy. Outer exit 1 retained: exact-name copy observation inconclusive. Checker corrected, no runtime change. [Details](desktop-ux.md#final-physical-acceptance-and-integration) |
| Login-stage verification (not an actual login) | 86adfcc7a5b6e98488ed028933e8f700e8a1d6c9 | `unityplasma-standalone-login-stage-BOagpWrT(1).zip`: exit 0, routing 9/9, no forbidden symbols. |
| Panel typography (clock, title, global menu) | accepted runtime `8eb85817fdab13770bc5dadccb320a5f47f2ffbf` | Cloud offscreen fixture 29/29 at DPR 1–2, mutations detected; first run `unityplasma-standalone-clock-XGcKPbXi.zip` exit 0 (size rejected); clock accepted at `d548893` (operator report); title/menu physically accepted by operator report; final archive not supplied ([details](clock-typography.md)) |
| Shared top-panel icon size | a9d8d2c runtime; in main | Operator-accepted physical appearance; host fixture five scales PASS; shell-only update preserved KWin/windows; cloud fixture 17/17 at DPR 1–2, mutation detected; fixture lacks generated panel background PNG ([details](panel-icon-size.md)) |
| Launcher virtual-desktop isolation (single monitor) | 34a6d8b runtime; in main | Physical PASS: `unityplasma-standalone-launcher-desktops-1FaXjRNA.zip` (11/11 steps including two touchpad swipes, moves and all-desktops; launcher within 0–6 ms of KWin desktop state; operator 3/3; host fixture DPR 1–2); nested KWin 6.7.5 11/11; offscreen fixture 85/85, 5/5 mutations. Multi-monitor and mixed-DPI outstanding ([details](launcher-desktop-isolation.md#physical-results)) |
| Panel drag-to-restore (single monitor) | 5480f3a runtime, 3ac876b checker; in main | Physical PASS: `unityplasma-standalone-panel-drag-r2xTQB7M.zip` (operator 4/4, three no-warp gestures, exact restore and anchor at fractional scale); deployment and activation in `unityplasma-standalone-panel-drag-DLFt2gqJ.zip`; nested KWin 6.7.5 PASS; offscreen fixture 32/32 at DPR 1–2. Multi-monitor and mixed-DPI outstanding ([details](panel-window-drag.md#physical-results)) |
| Direct standalone login and guarded live updates | fb7cc6f onward | Physical shell-only updates, KWin and window identities preserved |
| Controlled rollback | b97ea54 | Exact previous runtime restored; spontaneous failures still open |
| Pin reordering / global menu / window spread / file search | 525d4b5, c231cf1, 906ebfb, 0978ae6 | Scoped physical passes |
| Virtual desktops | 8888554 | Selector and touchpad switching |
| Native indicator menus | b8b0ac2 | Menu opens, Wi-Fi strength and audio/mic operations; detailed limits in status |
| Wallpaper and launcher tint | 4cefa07 / 165ff89 | Selection, tint and persistence visually confirmed |
| Native Super | 725b39a | Existing launcher action, unchanged saved binding |
| Shell resource baseline | 725b39a | Short samples; not stock or GPU comparison |
| HUD | e830b63 | Alt and native menu dispatch, operator-confirmed actual dialog |
| Overlay dismissal | fe76caf | Dash/HUD dismissed by touchpad virtual desktop changes; original desktop restored |

## Historical documents

- [controls-results](controls-results.md)
- [dash-baseline](dash-baseline.md)
- [dash-geometry-results](dash-geometry-results.md)
- [dash-results](dash-results.md)
- [global-menu-baseline](global-menu-baseline.md)
- [global-menu-first-results](global-menu-first-results.md)
- [group-quicklist](group-quicklist.md)
- [group-results](group-results.md)
- [indicator-baseline](indicator-baseline.md)
- [indicator-results](indicator-results.md)
- [launcher-art-baseline](launcher-art-baseline.md)
- [launcher-art-results](launcher-art-results.md)
- [launcher-baseline](launcher-baseline.md)
- [live-launcher](live-launcher.md)
- [live-task-results](live-task-results.md)
- [login-shell-first-results](login-shell-first-results.md)
- [menu-export-checkpoint](menu-export-checkpoint.md)
- [menu-export-results](menu-export-results.md)
- [native-panel-results](native-panel-results.md)
- [output-baseline](output-baseline.md)
- [output-first-results](output-first-results.md)
- [output-results](output-results.md)
- [panel-background-qualified](panel-background-qualified.md)
- [panel-baseline-results](panel-baseline-results.md)
- [panel-phase-results](panel-phase-results.md)
- [panel-raster-results](panel-raster-results.md)
- [panel-theme-results](panel-theme-results.md)
- [panel-typography-results](panel-typography-results.md)
- [physical-login-results](physical-login-results.md)
- [pin-results](pin-results.md)
- [pinned-launch](pinned-launch.md)
- [preview-evidence](preview-evidence.md)
- [preview-results](preview-results.md)
- [session-controls](session-controls.md)
- [session-import-results](session-import-results.md)
- [session-results](session-results.md)
- [typography-candidate](typography-candidate.md)
- [window-backend](window-backend.md)
- [window-controls](window-controls.md)
- [xenial-inventory-first-results](xenial-inventory-first-results.md)
- [xenial-inventory-results](xenial-inventory-results.md)
- [xenial-inventory-second-results](xenial-inventory-second-results.md)
- [xenial-wallpaper-results](xenial-wallpaper-results.md)

Architecture and routing history: [standalone architecture](standalone-architecture.md), [same-account session](same-account-session.md), [retired installation](experimental-install.md). Older historical content below may contain outdated stage directions; do not run them.

---

## Historical record — superseded where inconsistent

The material below is preserved as dated evidence. Do not execute old commands or interpret old pending/pass statements as current status. See [current status](status.md).

// Read-only independent KWin evidence for actual standalone layer surfaces.
(function () {
    function rect(r) { return {x:r.x,y:r.y,w:r.width,h:r.height}; }
    var screens=[], docks=[], fixtures=[];
    for (var s of workspace.screens) {
        var g=rect(s.geometry);
        g.name=s.name;
        g.scale=s.devicePixelRatio;
        g.workarea=rect(workspace.clientArea(KWin.MaximizeArea,s,workspace.currentDesktopForScreen(s)));
        screens.push(g);
    }
    for (var w of workspace.windowList()) {
        if (w.caption === "UnityQt Reload Fixture")
            fixtures.push({pid:w.pid,id:String(w.internalId),caption:w.caption,
                name:w.output ? w.output.name : "",x:w.x,y:w.y,w:w.width,h:w.height,
                normal:w.normalWindow,maximizeMode:Number(w.maximizeMode)});
        if (!w.dock) continue;
        docks.push({name:w.output ? w.output.name : "",pid:w.pid,
                    x:w.x,y:w.y,w:w.width,h:w.height});
    }
    console.log("UNITYQT_GEOMETRY "+JSON.stringify({screens:screens,docks:docks,fixtures:fixtures}));
})();

[Standalone restart pass and live task candidate](standalone-architecture.md).

[Task backend failure and direct wire protocol candidate](standalone-architecture.md).

[Direct protocol build and authorization failure](standalone-architecture.md).

[Direct protocol pass and independent Dash candidate](standalone-architecture.md).

[Standalone Dash pass and desktop background candidate](standalone-architecture.md).

[Independent desktop pass and direct global menu candidate](standalone-architecture.md).

[Standalone menu export failure and registrar discovery correction](standalone-architecture.md).

[Direct global menu pass and standalone tray candidate](standalone-architecture.md).

[Tray registration failure and corrective candidate](standalone-architecture.md).

[Standalone tray registration, rendering and removal pass; primary action candidate](standalone-architecture.md).

[Standalone tray primary activation pass and signal-driven refresh candidate](standalone-architecture.md).

[Standalone tray signal-driven update pass and global-menu signal candidate](standalone-architecture.md).

[Hybrid global menu refresh pass and independent dropdown candidate](standalone-architecture.md).

[Dropdown geometry failure and combined interaction candidate](standalone-architecture.md).

[Full-height menu interaction pass and cascading submenu candidate](standalone-architecture.md).

[Cascade gate blocked by nested output drift, diagnostic retry](standalone-architecture.md).

[Operator-directed native controls correction](standalone-architecture.md).

[Native controls build pass, blocked startup and fixed virtual-output retry](standalone-architecture.md).

[Virtual output startup pass, scale reset and guarded native display configuration](standalone-architecture.md).

[KScreen mutation failure and private KWin output configuration seed](standalone-architecture.md).

[Native application controls full pass and native tray controls candidate](standalone-architecture.md).

[Native tray qualification and window-art staging defect; native session menu candidate](standalone-architecture.md).

[Session controls and original window-art full pass; separate release runtime candidate](standalone-architecture.md).
