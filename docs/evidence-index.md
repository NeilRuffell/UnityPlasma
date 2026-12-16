# Evidence index — 15 December 2026

[Current status and per-revision archive hashes](status.md) is authoritative. Historical records listed below retain their original scope, results, failures and provenance; no historical checkpoint was altered to imply newer results.

## Open candidates

| Area | Branch | Evidence status |
|---|---|---|
| Panel drag-to-restore | `claude/panel-window-drag` | Cloud compile/link against 26.10 packages; offscreen fixture 32/32 at DPR 1, 1.25, 1.5, 1.75, 2; routing (9) and login-maintenance (4) tests; nested KWin 6.7.5 integration RESULT PASS (unityqt, gate-off, stock phases); physical attempt 1 at `5480f3a`: login maintenance PASS, guarded update PASS, plugin loaded in UnityQt login; physical attempt 2 (`c34739a` scripts): operator 4/4, three anchored no-warp gestures, exact restore at fractional scale, checker RESULT PASS after a classification fix (top-edge re-maximize is indistinguishable from Escape) ([details](panel-window-drag.md#physical-results)) |

## Current physical checkpoints

| Area | Revision | Evidence status |
|---|---|---|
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
