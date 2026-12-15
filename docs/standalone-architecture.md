# Current status — functional baseline / handoff

Latest preview evidence: revision d1ef46534a8d0f22ce838fe0311be5bb3bda471d, archive unityplasma-preview-upMPO6ic.zip (54 entries, CRC clean, outer/native/capture/geometry exit 0). See [preview results](preview-results.md). Prior two-output qualification ba6511c0f2e6e0475a4a7965d7c369bac608aded remains scoped to that revision. Physical pointer acceptance remains unconfirmed.

Environment observed: Kubuntu 26.10, Plasma/KWin 6.7.5, Qt 6.11.2 in earlier evidence; re-read package versions when needed. Local checkout ~/Projects/UnityPlasma/source. Candidate branch development/panel-baseline. Main remains 6ea46059081da923a55a63ecf69f55ab3408328a at this checkpoint. No production installation.

## Qualification matrix

| Component | Evidence-backed status | Remaining limitation |
|---|---|---|
| Native fixed containments | Physical shell layout audit passed at 4b0c1ff | Operator questions Plasma panel/widget dependency; standalone target not implemented |
| Panel background | Five software scales max RGB error 1 vs independent GTK source-derived strip; native capture also compared | Original VM and full historical comparison; effective window DPR vs screen DPR |
| Typography | Fractional-x development candidate improves four states | Native font inheritance and installed defaults at fb5ee6d not independently reverified; historical font resolution failed; VM matching remains |
| Launcher artwork | Five static scales and native geometry pass | Original composite comparison, wallpaper-derived background, live tint; native icon theme retained |
| Active window and controls | Native state/action-path pass | Physical clicks, exact title/menu selection and decorations |
| Launcher tasks and pins | Native minimize/reactivate/close and stopped pin fixture launch pass | Real app diversity, pin management, sorting, overflow, Trash |
| Grouping and quicklists | Two-window selection and quit pass | Historical menu style, actual spread, external app actions |
| Global menu | Initial export, structural change, sustained teardown and direct D-Bus leaf action pass; strict rename FAIL | Missing top-level rename update notification, actual popup pointer action, historical styling |
| Tray and clock | Registration/removal and six independently checked time samples pass | Post-removal pixels, rollover, actual indicator controls/calendar, compact historical layout |
| Dash | Catalog 132 apps on test host, filter/empty/launch/close pass; all three frames 900x570 logical, 1350x855 physical at 1.5 | Popup placement, actual keyboard/pointer use, lenses/files/blur/animation/Super |
| Session menu | Six available action routes and invalid rejection pass through intercepted adapter | Real native action execution deliberately not tested; popup styling |
| Multi-output | Two 1366x768 logical outputs at 1.5, four compositor-verified docks; fixture filtering on either monitor in separate runs | Cross-output movement, mixed DPI, work-area/maximize, hotplug/rearrangement and physical displays |
| Interactive preview | Startup capture and geometry pass | Physical interaction acceptance; matched original VM images |
| Historical appearance inventory | Ten packages authenticated; original wallpaper candidate rendered and compared | Original VM matching; optional pinned-font resolution failed; no icon theme integration |
| Performance | Not measured | Matched stock Plasma comparison |
| Production session | Experimental same-account login and physical layout audit passed at 4b0c1ff | Standalone architecture alignment, physical compositor geometry/input, logout cleanup and live update rollback pending |
| HUD | Not started | Last phase |

## Architecture and important decisions

Stock Plasma and KWin/Wayland remain in place. Custom fixed containments org.unityplasma.panel and org.unityplasma.launcher; no arbitrary generic widget layout. Panel height 24, launcher width 64 logical pixels; tile 54, icon 48, pitch 59. Native task models filter by containing screen geometry; one pair per output, tray on first output only in two-output test. This output policy is provisional, not established historical Unity policy. Stock appmenu/system tray are fixed children, native Kicker application model powers Dash, org.kde.plasma.private.sessions supplies SessionManagement on 6.7.5. Native power dispatch is replaced entirely in every nested staged package. Preview uses single output. No KWin/system library changes.

## Known defect details

Qt menu export GetLayout contains ProbeView after rename, but no corresponding top-level change signal; leaf ProbeOpenUpdated emits ItemsPropertiesUpdated. Importer retains ProbeEdit until a structural change. Strict test remains red; do not erase or redefine the assertion. Direct D-Bus action is not physical menu click evidence. See indicator-results.md and menu-export-*.

Wayland client mapToGlobal reports launcher y=0 while actual KWin dock y=24. Qt QScreen DPR can report 2 while compositor scale and QWindow DPR are 1.5. Use read-only nested KWin geometry and independent window DPR for placement/scale checks, not these client values as interchangeable measures. Panel strip selection currently uses Screen.devicePixelRatio: verify effective render scale before historical comparisons.

All previous passes are scoped to their revision, fixture and test setup. There has not been a comprehensive regression after every later change. No claimed percentage of visual fidelity or lower RAM/CPU/GPU usage.

[First same-account physical login and architecture concern](physical-login-results.md).

**Architecture reset:** operator confirmed standalone Qt shell, no plasmashell, containments or stock applets. All previous physical/functional results are legacy implementation evidence only. New independent edge-surface candidate not yet built or qualified on host. See [standalone architecture](standalone-architecture.md).

Standalone gate at 05ae444 built successfully with no Plasma libraries in ldd; initial readiness failed before captures or compositor audit. Correct scale source and add diagnostic evidence; retry pending. See standalone-architecture.md.

Independent UnityQt edge surfaces pass at 5e8c568: four docks, correct workareas and effective DPR, no plasmashell bus owner, clean shutdown. Standalone live application/maximize/restart gate next. See standalone-architecture.md; installed legacy session remains unchanged.

## Standalone restart pass — 07b575c

Archive unityplasma-standalone-reload-w7n12Pip.zip, 269321 bytes, SHA256 12de0f18b976c05e275210ae6491cc6079af7e26506962a1d9b5e13cb87b2946, 59 entries CRC clean, eight PNGs fully decoded (2049x36 panels, 96x1116 launchers). Revision 07b575caa1efb1378a82573c1611b700e11624c3. Outer, child, reload and both shutdown exits 0. KWin 4:6.7.5-0ubuntu1, Qt declarative dev 6.11.2+dfsg-2ubuntu1, LayerShellQt 6.7.5-0ubuntu1. Shell 270350 -> 270611, fixture PID 270513 and ID {d9f73d26-201f-4b4e-b978-9d5866cda2f7} unchanged, KWin owner :1.0 throughout. WL-0 maximized geometry (64,24,1302,744) -> (0,0,1366,768) during no-docks gap -> original rectangle, maximizeMode 3 throughout. Heartbeats 12/21/34. Both outputs' reserved areas and all four dock owners passed before/after. No plasmashell D-Bus owner in all phases. Portal registration/systemd/GVFS warnings remain. This is a real nested application-preserving restart, not yet a physical systemd update or rollback.

Next migrate existing native org.kde.taskmanager model wrappers to standalone QQuickView root surfaces. Backend reuse (not embedding applets) is an implementation decision consistent with native KDE services. New standalone panel/launcher QML keeps renderer and existing task trackers, enables real title/clock/task entries and connects action signals; Dash/session/tray remain absent. Test-only command protocol targets named fixture in private nested session and is enabled only with UNITYQT_TASK_GATE=1. Gate reuses successful reload assertions, then verifies output-filtered task visibility, active title/maximized controls, actual model minimize and reactivate, and unchanged compositor window ID/geometry after restoration. Does not test physical pointer, pin launch, close, restore or multiple windows. Test remains source-only, awaiting host build/run. Run bash qualify-standalone-tasks.sh; no installed changes. Existing legacy session stays in place.

## Task backend failure and direct protocol replacement

Archive unityplasma-standalone-tasks-vFjYQH61.zip, 140325 bytes, SHA256 a849b7f30ef8a19c265927a96353f84026678f476e10b49ef29a2caf91574a26, 19 entries CRC clean, four decoded PNGs (2049x36 and 96x1116 per screen). Clean revision 9e817e9fdef3682b8daeca54303143b19c8486cd, KWin 4:6.7.5-0ubuntu1, Qt 6.11.2, LayerShellQt 6.7.5-0ubuntu1. Build succeeded, first shell PID 271065, all four client readiness/capture markers present. Runtime maps show libtaskmanager.so, libPlasma.so and libPlasmaActivities.so; strict runtime dependency guard failed before launching fixture. Child/outer exit 1, no compositor snapshot or task assertions. Shell log reports PlasmaWindowManagement protocol not activated in time; denial is possible but not proven by that warning alone. No runtime crash claimed. Native launcher capture reviewed, pins rendered, live fixture absent. No change to installed session.

Reject libtaskmanager for standalone implementation, preserve strict no-libPlasma guard. KWin v6.7.5 src/wayland_server.cpp filters org_kde_plasma_window_management; src/utils/serviceutils.h matches canonical executable against KApplicationTrader desktop Exec and X-KDE-Wayland-Interfaces. Source protocol is named plasma-window-management.xml, a wire protocol not libplasma or an applet. Use installed PlasmaWaylandProtocols XML (package data only) and wayland-scanner C bindings, direct libwayland-client connection shared across all views. Bind version 13 deliberately, UUID and initial state, title/app ID/geometry/state and capability bits, skip taskbar/transients; center-based screen filtering mirrors libtaskmanager's geometry-center selection. No KWin fork, script bridge or permission bypass. Private desktop entry for exact binary and sycoca in disposable XDG before nested KWin startup, explicitly unset KWIN_WAYLAND_NO_PERMISSION_CHECKS. Log permission decisions. No production authorization installed. Use existing reload/task gate and same strict dependency assertion, no fake windows or fallback. Pins disabled until application launching is implemented. Current backend lacks icon payload, virtual desktop/activity filtering, transient activation handling, stacking and application menu use; screen filtering remains candidate until evidence. New code has not been compiled on host. Required build inputs may be absent (PlasmaWaylandProtocols XML, wayland-scanner and libwayland development); configure logs will identify missing packages. Retry bash qualify-standalone-tasks.sh. No host installation, logout or current-shell change.
