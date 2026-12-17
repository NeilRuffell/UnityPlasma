# Remaining work and acceptance gates

## Plasma application actions in launcher quicklists — candidate, not merged, 17 December 2026

Branch `claude/project-thread-er2exi`; shell-only, no re-login. Quicklists gain Plasma's generic application actions, each gated by Plasma 6.7.5's own predicate:
- Open New Window, for running applications, suppressed by desktop-action identifiers;
- Places, for file managers;
- Recent Files, from PlasmaActivities Stats;
- media controls, from Plasma's own Mpris2Model;
- Mute, using Plasma's stream matching over KF6PulseAudioQt.

These are shown in Unity rendering, with no application-specific rules. Cloud evidence, not physical:
- generic fixture 66/66 at DPR 1–2, with every capability present and absent, and activation observed;
- popups, desktop-isolation and reorder regressions pass;
- the release shell links without libPlasma or libtaskmanager.

Physical qualification needs three -dev packages first. See [application-actions.md](application-actions.md).

## Launcher icon reordering (Unity 7 animated drag) — physically accepted, not merged, 17 December 2026

Operator accepted the physical behaviour and appearance. Follow-up corrections: fixed Unity durations, with KDE speed integration removed; settled-frame evidence now attributed. The baseline CPU comparison is accepted as inconclusive. See [launcher-reorder.md](launcher-reorder.md#physical-acceptance-and-corrections-17-december-2026). Original candidate summary:

Branch `claude/project-thread-j8v93b`; shell-only, no re-login. Dragging a pinned icon now behaves as follows:
- Neighbours slide apart to show the insertion slot: 200 ms linear, Unity 7.4.5 `CENTER_SAVED`.
- The dragged icon is a Wayland drag-and-drop icon that follows the pointer outside the launcher.
- Leaving the launcher closes the gap and returning reopens it: 125 ms.
- Escape or a release elsewhere restores the order. A drop persists once.

The drag starts after 15 px or a 250 ms hold, as in Unity. Durations were initially scaled by KDE's animation speed; that integration is now removed. Persistent order is untouched during the drag, and slots come from logical Column coordinates.

No recording was received; upstream source is the reference. Cloud evidence, not physical:
- Offscreen fixture: 49/49 at DPR 1–2, with 7/7 mutations detected.
- Nested KWin 6.7.5 with the real Wayland drag: 9/9.
- Baseline versus candidate under identical input: idle has 0 frames and unchanged CPU; an active drag costs about 2 % of one core more with software rendering.
- Popups and desktop-isolation regressions pass.

Details and physical command: [launcher-reorder.md](launcher-reorder.md).

## Launcher tooltips and quicklists — physically accepted, not merged, 16 December 2026

Branch `claude/project-thread-71o2ky`, runtime `c6f5d3c`. The operator accepted it physically (`unityplasma-standalone-launcher-popups-aGzEhBhh.zip`). The archive's five checker failures were 3 answer-parsing false negatives, 1 KWin fade-out sample and 1 unsynchronised leave sample (inconclusive); no runtime defect was found, and the tooling has been corrected. It is not merged, pending final review. Root cause of the clipped tooltips and bottom-anchored menus:
- Item-type Controls.ToolTip is drawn inside the 64 px launcher scene.
- The Controls.Menu window positioner is anchored to the whole launcher.
- QtWayland's default slide constraints let KWin push popups out of the dock's exclusive zone.

The candidate replaces these with Unity 7.4.5 tooltips and quicklists. They are xdg_popups of the launcher layer surface with an explicit positioner, drawn from shared procedural vector chrome. Quicklist content follows GetMenus, with KService/KIO desktop actions, LauncherEntry/D-BusMenu exporters, current-desktop windows, persistent Lock/Unlock and Quit. Panel indicator and tray hover tooltips are removed.

Cloud evidence (not physical):
- Offscreen fixture: 88/88 at each of DPR 1–2.
- Launcher desktop regression PASS, with mutations detected.
- Nested KWin 6.7.5: 45/45 at scales 1 and 1.5.

No screenshots were received, so visual fidelity rests on the upstream source only and there is no matched capture. Physical command and details: [launcher-popups.md](launcher-popups.md).

## Panel typography (clock, title, global menu) — accepted and integrated, 2026-12-16

Accepted runtime `8eb85817fdab13770bc5dadccb320a5f47f2ffbf` from `claude/clock-typography`, integrated into main. Unity 7.4.5 drew the clock as an indicator label: system general font, regular, `#dfdbd2`, Ambiance `.unity-panel` four-sided 1 px `#333` outline, floor-centred. The clock keeps the native family, uses Unity's 11 pt regular (operator direction after the first physical run, where the clock was the host's 10 pt), adds the missing outline and uses Unity's explicit vertical formula. Icon sizing and geometry are unchanged. Cloud fixture 22/22 at DPR 1–2, with the mutations detected. First candidate `cd0c08d` physical run: exit 0, shell-only update preserved KWin and windows, outline visible; size rejected. Clock at `d548893` accepted by the operator (report only). The title now uses Unity's Ubuntu Bold 11 size and weight, and the global-menu labels Unity's 11 pt regular with outline and padding 6, all in the native family; fixture 29/29, panel-drag 5/5 scales. Title and menu physically accepted by operator report on 16 December 2026; no final archive supplied. Details: [clock-typography.md](clock-typography.md).

## Shared top-panel icon size — integrated into main, 2026-12-16

Merged from `claude/project-thread-m0ljmx`. One property, `PanelSurface.panelIconSize`, default 22 DIP from Unity 7.4.5 `PanelIndicatorEntryView.cpp` (`RawPixel(22).CP(dpi_scale)` for every indicator entry), now sizes the session, native indicator and tray icons, replacing the hardcoded 16 and 20. Hit cells, spacing and panel height unchanged. Cloud offscreen fixture 17/17 at DPR 1–2 with mutation detected; panel-drag regression PASS. Physically accepted at runtime `a9d8d2c` (host fixture five scales PASS, shell-only update preserved KWin and windows; operator report). Fixture limitation: missing generated panel background PNG warning in fixture logs, not a runtime defect. Details: [panel-icon-size.md](panel-icon-size.md).

## Launcher icon correction — 2026-12-16

Runtime candidate `086ba23d2a777b26384c9b74a63a162253d4dd1a`: asynchronous KWin QIcon transfer, desktop-entry StartupWMClass matching, catalog fallback and grouped icon quality selection. Operator confirmed corrected launcher icons on the physical laptop and approved merge. No application-specific exceptions added. Automated regression matrix and independent runtime event-path verification remain outstanding.


**Functional desktop integrated into main — single-monitor physical acceptance:** runtime `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9` (`codex/desktop-ux`). Cloud and host fixtures 315/315 each; guarded update PASS. Operator explicitly accepted all desktop functionality, second copy, rename editor and gestures. Raw physical archive exit 1 is retained as an inconclusive automated copy observation, not a demonstrated runtime defect; checker corrected without runtime changes. No repeat physical gate required. See [desktop UX](desktop-ux.md#final-physical-acceptance-and-integration).

## Launcher virtual-desktop isolation — integrated into main, 16 December 2026

**Physically qualified for the tested single-monitor configuration.** Fixes a defect found in physical use: the launcher showed running markers, counts and spread for windows on other virtual desktops. The launcher now uses KWin's own state from the existing Wayland connection: per-window desktop membership, and the desktop current on each output from `org_kde_plasma_virtual_desktop_management` v4. It filters to the current desktop before grouping; pinned icons are unchanged.

- Installed runtime `34a6d8b`, deployed as a shell-only guarded update with no re-login. The operator approved fast-forwarding `claude/project-thread-nl2y0m` into main; the merge adds documentation only.
- Physical evidence: `unityplasma-standalone-launcher-desktops-1FaXjRNA.zip`.
  - Checker PASS on all 11 steps, including two native touchpad swipes, window moves and all-desktops handling.
  - Host fixture PASS at DPR 1–2.
  - The launcher followed each KWin desktop-state change within 0–6 ms.
  - Operator 3/3.
- Cloud evidence: offscreen fixture 85/85 with 5/5 mutations detected; nested KWin 6.7.5 11/11; panel-drag regressions PASS.
- **Outstanding:** multi-monitor, mixed-DPI and per-output desktop qualification.

Details: [launcher-desktop-isolation.md](launcher-desktop-isolation.md#physical-results).

## Panel window drag-to-restore — integrated into main, 16 December 2026

**Physically qualified for the tested single-monitor configuration.** The operator approved fast-forwarding `claude/panel-window-drag` (qualified at `3ac876b`) into main. Installed runtime: shell from the guarded update at `5480f3a`, plugin sha256 `7767f237…`, `start-session` `b50f947…`; nothing was reinstalled or restarted for the merge. Evidence: `unityplasma-standalone-panel-drag-r2xTQB7M.zip` (attempt 2, PASS) and `unityplasma-standalone-panel-drag-DLFt2gqJ.zip` (attempt 1, deployment). **Outstanding:** multi-monitor and mixed-DPI qualification. The feature adds maximized-window drag-to-restore from the top panel. It uses a session-exclusive KWin plugin that calls KWin's native pointer-anchored move: no `request_move`, no pointer warp. Investigation, design and evidence levels: [panel-window-drag.md](panel-window-drag.md).

How it is installed and activated:
- The plugin lives only under the owned UnityQt root.
- Only a UnityQt login points its KWin at the plugin, through a runtime `plasma-kwin_wayland` drop-in that `start-session` writes and removes. An environment gate adds a second check.
- Ordinary Plasma never discovers the plugin.
- Login maintenance (`login-maintenance-standalone.sh`) installs the plugin and `start-session` atomically. It leaves the manifest-pinned registration untouched. Guarded shell-only updates are unchanged and carry the plugin forward.

Verified so far:
- Compile and link against Kubuntu 26.10 KWin 6.7.5 and Qt 6.11.2.
- Offscreen fixture: 32/32 checks at DPR 1–2.
- Routing and maintenance tests.
- **Nested KWin 6.7.5 integration: PASS.** Real release shell, private bus, three anchored gestures with no warp, exact restore geometry, Escape cancel, caller refusals, gate-off, and stock non-discovery.

Physical attempt 1 (`5480f3a`): login maintenance and the guarded update passed. After re-login the plugin was loaded through the session drop-in. The qualification gate gave a false negative (`kwin_wayland` is not dumpable), which is now fixed. Physical attempt 2 then passed: operator 4/4, three no-warp gestures, exact restore and anchoring at fractional scale, and checker RESULT PASS after correcting how maximized endings are classified (no runtime change). Deployment requires `kwin-dev extra-cmake-modules libdrm-dev libvulkan-dev libwayland-dev` on the host, one login maintenance run, and a controlled logout/login.

## Current standalone checkpoint — 15 December 2026

**Main integration checkpoint:** last physically qualified runtime fe76caf; full development history integrated into main with development/panel-baseline retained. Documentation-only integration does not change installed runtime. The selected same-account UnityQt Wayland session uses standalone Qt shell surfaces with KWin and native KDE services; no plasmashell process, Plasma widgets or panels. Guarded updates preserve KWin and ordinary windows. The full history below includes superseded legacy results and is not a current release matrix. Clean registration of the latest revision is still manifest-pinned to an earlier historical stage and must be requalified before release.

- Qualified on the physical laptop: launcher pin/drag/reorder, Trash, virtual desktop selector and touchpad switches; app/file Dash; native Super launcher action; active-window global menu; indicator menus; wallpaper selection, native launcher/Dash tint and persistence; native Alt HUD with operator-confirmed About action; Dash/HUD dismissal on desktop change.
- Latest integrated smoke at e830b63 reported all checks working except overlay persistence; targeted physical verification at fe76caf resolves that specific defect. No claim that a new full integrated smoke was rerun after the fix.
- Shell resource sample at 725b39a: 0.30% idle / 0.50% Dash-visible CPU of one core; PSS 157702 KiB, unchanged between two 10-second samples. No multi-monitor, long-run, GPU, or stock Plasma comparison established.
- Pending: operator-directed visual refinements; physical external/mixed-DPI monitor and hotplug testing; clean login/logout and normal Plasma return without losing its launcher settings; final release packaging/qualification. No production-ready or exact historical visual fidelity claim.
- The KIO helper exemption has not been physically exercised with a worker present despite successful later updates. Keep window-preservation and automatic rollback guards unchanged.


The detailed gates below are retained; the operator-approved implementation order in [session scope](session-scope.md) takes precedence. User requested Unity 7 fidelity and HUD last. Keep native stack; prefer small source-grounded, independently testable patches.

1. **Interactive preview / visual reference acquisition.** Obtain whole desktop screenshot at known logical resolution, scale, theme, wallpaper and window states. Confirm startup/exit and basic pointer interactions. Capture matched original Ubuntu 16.04 Unity 7.4.5 VM states; identify font package, theme, icon versions and settings. Preserve original image files, provenance and hashes. Compare matched crops, geometry, luminance/color and difference maps; do not invent fidelity targets or scores. Existing source-derived GTK strips are not VM captures.
2. **Panel and launcher appearance.** Match typography, shadows, spacing, active/inactive title policy, hover, original button assets, indicators, wallpaper-derived launcher color, backlight composition, marker positions and original Unity-specific artwork (not application icon themes). Reuse shared rendering sources. Address panel effective DPR distinction. Compare five scales (1, 1.25, 1.5, 1.75, 2), actual nested and physical outputs. Validate original window decorations using native theme/decorations, not a KWin fork; do not overwrite other projects.
3. **Launcher and Dash interactions.** Implement Trash, persistent pin/unpin/reorder, overflow, actual window spread (current grouped click is a menu substitute), app actions. Dash: historical geometry and lenses, local file search, keyboard navigation/Super, blur and animations; verify actual popup placement and focus. No external search scopes by default without explicit design decision.
4. **Global menu and indicators.** Preserve the strict rename failure and investigate a shell-side compatibility fix without modifying system libraries; qualify real menu popup/action paths, title/menu transitions. Refine tray width, clock/calendar, audio/network/battery and session menu against original references. Test post-removal visuals and minute rollover. Never trigger real power actions during nested tests.
5. **Displays and layout.** Mixed DPI, different resolutions, cross-screen window movement, reserved workarea/maximized windows, hotplug, arrangement changes and actual monitor testing. Compare compositor geometry and independent window DPR for each output. Resolve original Unity monitor policy with references before production; do not assume tray-only-first or screen-local launcher is historically exact.
6. **Desktop integration and production readiness.** Wallpaper, keyboard shortcuts, session defaults, complete application/window integration, dedicated login session and reversible installer/uninstaller. No host installation/merge without explicit approval. Benchmark stock Plasma vs UnityPlasma under matched conditions (idle and representative workloads; RAM/PSS, CPU, GPU where measurable, startup; disclose methodology and variability). No unmeasured savings claim. Run relevant full regression and document recovery.
7. **HUD last.** Native menu search and activation, scope, keyboard workflow, historical visual comparison; qualify after preceding shell work.

## Next concrete task

Standalone edge surface gate passed at 5e8c568. Run `bash qualify-standalone-reload.sh` for actual maximize and application-preserving standalone process restart, retaining independent geometry assertions. Then task/application models, independent desktop and service lifecycle, native login and rollback, physical tests and fidelity. See [standalone architecture](standalone-architecture.md). HUD last.

Standalone restart and actual maximize gate passed at 07b575c; next live task model gate, standalone title/launcher state and minimize/reactivate. No physical deployment yet.

Live task gate at 9e817e9 failed: libtaskmanager transitively loaded libPlasma and libPlasmaActivities, protocol activation warning. Direct KWin wire-protocol replacement candidate; strict no-Plasma guard retained. See standalone-architecture.md.

Direct protocol backend built at 3004caf; KWin rejected the interface declaration. Source-confirmed KConfig comma-list syntax correction, retry pending. No runtime geometry or task test reached.

Direct window backend and task gate passed at 02f600c without libPlasma/libtaskmanager. Independent Dash/KService/KIO candidate next; no installed changes.

Standalone Dash and native KIO fixture launch passed at b12f537, 134 apps, exact private launch environment, task/restart regression passed. Independent desktop background candidate next. Real systemd launch and physical input still pending.

Independent desktop background gate passed at e7209fe; full-output geometry, stacking, capture continuity and task/Dash/reload regressions. Standalone global menu initial import/rendering candidate next. No physical deployment.

Global menu gate 89c5a2e compiled and passed prior regressions, but Qt fixture reported native false and KWin menu address empty. Add guarded Wayland registrar discovery ownership; retry pending. No popup/input or X11 registrar qualification.

Direct standalone menu import passed at 843af6e including strict property rename and real callback. Popup and efficient refresh remain pending. Independent StatusNotifier tray candidate next; no installed changes.

Standalone tray gate 12e7ebf failed registration and QML model access; preceding regressions and both shutdowns pass. Correct separate same-process D-Bus connections and QML model visibility; retry pending.


Standalone tray gate passed at 0d0c3a5. Next `bash qualify-standalone-tray-actions.sh`: primary action from the rendered tray delegate, native application callback and stale-item rejection. No installation; physical pointer input, context menus, scroll and production service lifecycle remain pending.


Standalone tray activation passed at 4604ba4. Next `bash qualify-standalone-tray-signals.sh`: replace fixed-interval tray refresh with authenticated item signals, and require a real changed icon and retained registration, activation and removal. No installation or physical pointer qualification.


Standalone tray signal gate passed at 72d9f14: exactly two item property fetches, real changed pixmap, retained registration and activation/removal. Next `bash qualify-standalone-menu-signals.sh`: direct menu notifications and active-endpoint refresh, 2s silent-exporter compatibility fallback, extra same-title rename gate. No installation.


Standalone hybrid menu refresh passed at 66c3b37, including same-title ProbeNavigate rename and native property/layout notifications. Next `bash qualify-standalone-menu-popup.sh`: independent first-level dropdown, native AboutToShow and enabled action callback, disabled/separator handling and dismissal. No installation.


Standalone dropdown at 21f7c1b compiled and all automated checks returned zero, but independent capture review FAILED: popup 240x2 logical, 360x3 physical, rows total 64 logical px. Do not accept prior visual gate. Next `bash qualify-standalone-menu-interaction.sh` batches corrected geometry, scroll bounds, native checkable action and state refresh, label-toggle dismissal/reopen and exporter-close dismissal with prior regressions in one build/run. No installation.


Standalone menu interaction passed at 6dceb83; full-height 360x99 popup, checked/unchecked 360x87 captures, callbacks and dismissal verified. Next `bash qualify-standalone-menu-cascade.sh`: first cascading submenu, reopen and nested native action, disabled/wrong-parent/stale rejection plus prior combined gates. No installation.


Cascade attempt at 8a07cc8 compiled but was blocked before menu testing: WL-1 changed from 1366x768 to 1366x770 during shell-free interval, strict geometry check failed. Cause unconfirmed. Retry `bash qualify-standalone-menu-cascade.sh` without moving/resizing nested windows; new three-phase topology diagnostic preserves all strict gates. No runtime change, no installation.


Operator correction: standard controls MUST use native application style. Custom QML menu renderer retired, replaced by QMenu/QAction/QActionGroup with recursive submenu import, native keyboard/hover/check state/placement/dismissal. Dash search and close button use unmodified standard Qt Quick Controls; Unity-specific composition and art retained. Next `bash qualify-standalone-native-controls.sh` batches recursive native menus, check state, real private nested compositor pointer/keyboard input, Escape/outside-click/close dismissal, guarded dispatch and all affected prior gates. No main merge or install; source candidate not yet compiled or tested.


Native controls at bdcbe67 compiled/linked successfully, but KWin startup did not reach the test child. No native menu runtime evidence. Next `bash qualify-standalone-native-controls.sh`: fixed virtual KWin outputs (1366x768 logical at 150%, two outputs), explicit unique private socket, PID-verified private D-Bus readiness, supervised child launch with independent diagnostics. Strict prior geometry/continuity and interaction gates retained. Automated virtual qualification is separate from windowed/physical output evidence. No installation.


Fixed virtual compositor startup passed at fd20113; shell and fixture started and rendered, but virtual outputs defaulted to scale 1 and 2049x1152 logical instead of 1.5 and 1366x768. Strict before geometry check stopped qualification, menu tests not reached. Next `bash qualify-standalone-native-controls.sh`: configure the exact two private virtual outputs using native kscreen-doctor in-process Wayland backend, reread configuration and require physical mode 2049x1152, scale 1.5, explicit adjacent positions before launching shell. Preserve all strict independent KWin/Qt gates. No host settings changes or install; requires existing kscreen-doctor utility (presence on test host not yet verified).


At ea942db, KScreen enumerated both private virtual outputs but failed to apply scaling (Cannot find output with id 1). No shell launch. New candidate 33c87ab seeds only fresh private KWin configuration before compositor startup, matching EDID-less virtual outputs by connector name, and verifies actual geometry independently before starting shell. All later strict gates retained. Next bash qualify-standalone-native-controls.sh. No installation or host display changes.


Combined native controls FULL PASS at 3eef62f: two fixed virtual outputs at 150%, native Oxygen QMenu inherits QApplication style and palette, recursive submenu depth two, real nested compositor pointer/keyboard activation, checked state, Escape/outside-click and exporter-close dismissal, stale rejection and prior regressions. All recorded statuses zero. Next bash qualify-standalone-tray-controls.sh batches existing importer/QMenu reuse for tray context menus, secondary activation, scroll protocol, themed tooltips and previous affected gates. Candidate not compiled or runtime tested; physical login and standalone session controls still outstanding. No installation.


Native tray controls passed at 2206d1f (native Oxygen context menu, middle click, actual action callback, Scroll reply, tooltip data and stale rejection; prior automated gates zero). Independent review found missing window artwork assets.js; previous task checker verified capabilities, not actual controls. Next bash qualify-standalone-session-controls.sh: restore original pinned Unity window-art staging, require actual loaded controls and capture the panel, route fixture minimize through the real control guard, and batch native session menu with log-only qualification actions and disabled/invalid rejection. Real session action backend and direct login remain outstanding. Candidate not yet compiled/runtime-qualified. No installation or logout.


Session menu and restored window artwork FULL PASS at ef8f99c: all statuses zero, 12 SVG hashes matched, visible controls and minimize guard, native Oxygen QMenu and five intercepted actions, disabled/invalid rejection. Next bash qualify-standalone-release.sh builds a separate release executable from the shared surface/backend code without fake-input or test command processing, starts it in the same private virtual compositor after the probe exits, asserts app/KWin and geometry retained, no Plasma linkage or input authorization, graceful shutdown. Real session routes use KDE authorization, ScreenSaver, LogoutPrompt and logind; actual system actions disabled in isolated smoke. Direct login registration, native service lifecycle, physical testing and rollback still pending. No install or logout.


## Separate release runtime nested gate passed — 4d85744

Archive unityplasma-standalone-release-0ZUQHUCc.zip, 8,442,220 bytes, SHA256 81b9ac64d9e200eb3f3e10434ab6c058e92ba1b38b3b1cd06f63879c0285b24f, 202 entries CRC clean and PNGs decoded. environment.txt identifies clean candidate revision 4d85744ef55620b1614a6b96937ffd7107de1dd2. Every recorded status is zero; deliberate unauthorized session rejection returns 2. Two fixed virtual outputs, native menu/tray/Dash/session-control captures reviewed; shell-only restart retained fixture PID 311381, UUID {96eaf60a-bf00-4bc1-8681-ecbc9ad9b45f}, KWin owner and restored geometry (64,24,1302,744). Separate release runtime starts with nativeActions false; no fake input authorization or Plasma shell; graceful exit and released names. Actual session/power dispatch remains untested. Qt reports screen DPR 2 in release log, distinct from recorded compositor scaling 1.5; no physical or historical fidelity claim.

Next: `bash qualify-standalone-login-preflight.sh` gathers installed native session entries, service units/dependencies, ownership and legacy checkpoint metadata without starting or stopping services, installing, launching a nested desktop or requiring sudo. This is a read-only integration inventory, not login qualification. Use its exact host evidence to design the standalone supervisor and reversible registration while retaining native KWin, native services, stock Plasma and AirClassic override. Physical login, live rollback, indicators, mixed-DPI/hotplug, fidelity, performance and HUD remain open.


## Standalone login preflight and staged candidate

Read-only archive unityplasma-standalone-login-preflight-kA0gVRlp.zip (9,068 bytes, SHA256 8825647a9bf5fe0cd726b563da6fe1a10093c96d8a98e10ab3fd311fbce54358, five entries, CRC clean, exit 0) identifies 7bd3418 with no tracked changes. Currently logged into legacy unityplasma-experimental, KDE Wayland via SDDM, Plasma/KWin 6.7.5. Native plasma-core.target Wants plasma-plasmashell.service, stock service Type=dbus BusName=org.kde.plasmashell, PartOf=graphical-session.target, Restart=on-failure and 3 starts/60s. Confirmed native KWin wrapper, ksmserver, kded6, PowerDevil, polkit agent active; ScreenSaver, tray and menu registrar owned; LogoutPrompt and Shutdown not currently owned (activation behavior remains untested). AirClassic persistent 90-airclassic.conf and legacy runtime 99-unityplasma-session.conf both present. No live conversion.

Candidate: separate UnityQt login entry (keeps KDE desktop designation for native service/autostart compatibility), own runtime state and exact runtime-only 99-unityqt-session.conf for the native shell unit. Override ExecStart and Type=exec, clear BusName to avoid pretending to be Plasma; keep stock unit dependencies, restart policy, KWin and other services. Reuse previously tested route pattern, validate selected session/UID/Wayland and no other active KDE session, reject unknown overrides, preserve AirClassic and legacy installed entry. Stale owned route can fall back to validated stock command, explicit recovery removes only exact drop-in. Native shell-only process gets UnityQt:KDE and unityqt session identity, no qualification or loader variables; other native services remain KDE. Separate display-manager entry and exact window-protocol desktop declaration staged only. No fake input authorization. No root installation, service restart, current-session changes, or actual native power calls. Tests of mocked selected-login guard, exact drop-in, fallback/native dispatch and recovery passed locally; host staging, effective systemd routing, actual native readiness, native services without plasmashell, stale cleanup after abnormal termination, shell-only update and app preservation remain unqualified. Initial startup must verify real readiness, not Type=exec alone. Existing service default cgroup stop behavior may affect forked fallback apps; do not claim live updates until exact physical launch and rollback gate passes.

Next `bash qualify-standalone-login-stage.sh` builds the release and stages native artwork/QML, route/tests, version manifest and protocol/login entries, without registering. Review staging evidence before explicit registration approval. No repeat of unchanged nested gate.


## Standalone login payload stage PASS — f85451c

Archive unityplasma-standalone-login-stage-gbTCH38I.zip, 58,818 bytes, SHA256 71a4871b5856e2615ade99c1a20ca4335a4331cd7596425fe4e733b408cd0d1f, 31 entries CRC clean. Revision f85451c96155fc00601b171506c78e213b740a9f, no tracked changes, exit 0, five route mock tests passed, production executable and launcher-art built, linkage guard and forbidden strings passed. Staged 265 file manifest SHA256 9c5a2055889f9c0ef52b571ec58083a05745cea7c0dbfaa5a2bb7c924696dcb0. Exact payload at sandbox/standalone-login-stage-bltMhU7r/payload; manifest at evidence/standalone-login-stage-gbTCH38I/payload-manifest.json. No actual login or runtime unit changes.

Candidate registration exclusively installs the accepted manifest-matched payload and native window protocol desktop file under a new owned root and new SDDM entry; original legacy and stock entries untouched. Refuses replacement, changed dependencies or active standalone route; explicit sudo only, no daemon reload or service restart. Rollback from a non-UnityQt session: sudo python3 tools/register-standalone.py remove (owned registration only); stale route recovery as user: /usr/local/share/unityqt-standalone/start-session --recover-route (rejects live route). Installer syntax checked only; registration requires operator execution. If registration succeeds and operator chooses to transition, save work, log out once and select UnityQt (Wayland, Standalone Experimental) with existing account. Read-only physical audit: bash /usr/local/share/unityqt-standalone/session-check.sh; upload unityplasma-standalone-physical-*.zip. Audit checks real release readiness journal, native action mode, KWin protocol, no plasmashell, core service ownership and active units, actual output report and stock config hashes; visual screenshot and ordinary application interaction still needed. If login fails, select previous working UnityPlasma or stock Plasma from SDDM; no automated power/real action tests. Actual login, readiness, service independence and cleanup unverified until host evidence. Live updates with app-preserving rollback remain next after physical login.


## First standalone physical login failed; route syntax repair

Operator reports black screen and reboot. Targeted previous-boot journal unityqt-diagnostic.txt shows SDDM selected unityqt-standalone.desktop, authenticated and invoked its wrapper at 17:26:41; systemd reported `99-unityqt-session.conf:4: Invalid bus name, ignoring:` and SDDM helper exited 1 at 17:26:42. No new KWin or release shell startup. Root cause identified in route v1: empty BusName assignment is rejected/ignored by installed systemd, contradicting the wrapper's empty BusName guard. Change to valid distinct org.unityqt.Shell metadata with Type=exec (does not require UnityQt to claim the name), verify actual loaded property, retain exact runtime drop-in cleanup. Persistent user-state login.log captures early errors and native startup output. Five routing unit tests and local systemd-analyze verify of Type=exec/BusName=org.unityqt.Shell passed; actual host login still unqualified. Repair script checks installed root marker, exact old/new wrapper hashes and absent active standalone drop-in before replacing only the wrapper atomically. No rebuild, re-registration, live service restart or stock/legacy change. Host can test the syntax via transient no-op Type=exec unit before applying repair. On next login failure recover previous working session and obtain ${XDG_STATE_HOME:-$HOME/.local/state}/unityqt/login.log as well as filtered journal. Do not claim other native services or actual readiness established.


## Physical login route v2 works; shell exits before readiness

Operator confirmed repaired wrapper installed at ed2a8ec, login now restores windows, but standalone shell absent. unityqt-shell-failure.txt shows native shell unit starts and exits status 2 three times, start-limit-hit, no UNITYQT_START. Installed systemd environment Wayland, KDE, wayland-0; org.kde.plasmashell unowned. Qt QGuiApplication parses --session as its own session restore option (normalizes double dash then processes -session), consuming the following argument before UnityQt checks argc. Rename release mode to --unityqt-session throughout route and negative private gate; require actual native-session environment rejection message in future nested gate rather than relying solely on status 2. Add explicit early failure diagnostics and shell-local QT_QPA_PLATFORM=wayland. Mock routing tests passed; source compile and physical behavior pending. Repair command checks exact failed active-route unit, no running shell, clean checkout, builds only release runtime, verifies linkage, explicitly sudo replaces only owned installed wrapper and executable with backups, resets failed unit and starts shell only. No logout or compositor restart. Run bash repair-standalone-runtime.sh from existing working windows inside standalone session; report output; if ready run installed session-check.sh. Live full update/rollback still not qualified.


Physical shell argument repair at 65a25c1 built and installed successfully; operator logs show actual eDP-2 1707x1067, Qt screen DPR 2, Wayland window protocol bound 13 (advertised 20), application catalog 134, registrar acquired. Native startup then exits 15 UNITYQT_TRAY_WATCHER_FAILED. Existing watcher ownership is a plausible cause (not yet verified); next repair logs busctl status and adds native external watcher client mode: keep authenticated existing watcher, register own host, import snapshot and signals, authenticate unique owner/item UID/pid and reuse model/menu/actions. Keep private nested watcher ownership strict. Native watcher initialization failure now degrades tray rather than aborting shell, no takeover or native service restart. External watcher support and physical shell startup require host compilation and runtime evidence. Run bash repair-standalone-tray.sh inside current failed standalone login; replaces only binary with backup, resets/starts shell unit only. No logout. Then run physical audit if ready. No physical tray interaction or hotplug or live full update claim.


## First physical standalone session PASS — runtime 9cc8002

Actual archive unityplasma-standalone-physical-0C0tVZslDH.zip, 3,629 bytes, SHA256 73a1d199b9e88db1fe0d946d614fc51b2c293d8c1796dd651db7ae4e193cddfb, six entries CRC clean, exit 0. Separate full desktop screenshot reviewed: visible top panel, launcher, two tray items and desktop background; plain fallback background, not historical fidelity verification. Active direct unityqt-standalone Wayland route, shell PID 12386, KWin wrapper PID 8896, actual output eDP-2 2560x1600, logical 1707x1067, scale 1.5; Qt screen DPR reports 2. RELEASE_READY 1 nativeActions true, window protocol 13 (advertised 20), 134 applications, actual native external watcher :1.688 registered host and imported two items, native AmbianceQt menu style with actual exporter and AboutToShow replies. KWin/ksmserver/ScreenSaver/PowerDevil/polkit/kded active; org.kde.plasmashell absent; stock config hashes unchanged. No actual real power actions tested. Invalid icon theme and some SVG parse warnings recorded; physical mixed output/hotplug, actual full tray interactions and historical visual fidelity outstanding. Installed payload revision file still original stage because targeted binary repairs had not updated it; runtime identity inferred from operator build output and external watcher logs. Fresh login with all repairs, cleanup after logout and actual power action routes still require qualification.

Next `bash update-standalone.sh`: staged shell payload plus exact version/route/login identity checks, root-owned prepare/swap/rollback transaction, refuses shell unit cgroup containing any process other than shell. Read-only KWin script snapshots ordinary window IDs/PIDs, no titles, no input; preflight must succeed before stopping anything. Stop/start only verified UnityQt service, compare original KWin owner/PID and all original ordinary window IDs/PIDs, require new shell readiness and no plasmashell; rollback old payload on failed checks, retain previous payload on success. Stage reused release build without repeated nested gates. Local mocked-ownership transaction switch/rollback/commit tests and syntax checks passed; actual systemd/cgroup, KWin snapshot, rollback and physical app continuity unverified. Operator should keep Konsole and a normal application window open, avoid launching/closing windows during update, upload one live-update ZIP. Abnormal process interruption or failed rollback may leave an owned transaction requiring explicit recovery; no claim of crash-proof atomicity. No KWin restart/logout, no modification of other services or login registration. HUD last.


## Physical live shell update PASS — fb7cc6f

Accepted archives unityplasma-standalone-live-update-iepWDC36.zip (14,563 bytes, SHA256 d2646f2281ef57ea5a3600e587f282bd67d788684098c1a0832066442ff184af, 13 entries) and unityplasma-standalone-login-stage-qxAJRJU2.zip (58,828 bytes, SHA256 bf00850f5597865408f5b5da31281e9ec419e1edf40613b53eb991aa07223257, 31 entries), CRC clean, exit 0. Installed revision fb7cc6f, shell PID 12386 -> 13003, KWin wrapper PID 8896 and owner :1.671 unchanged, all three ordinary windows retained exact IDs and PIDs 9052,9662,9050. Native release ready, external watcher :1.688 imported two items; previous runtime retained. Successful update path qualified on this single-output physical session; not an automatic rollback failure-path test. Next run `bash update-standalone.sh --qualify-rollback evidence/standalone-login-stage-qxAJRJU2/payload-manifest.json`. Reuses exact installed qualified stage (no rebuild), deliberately rolls back after verified candidate readiness, restarts only shell, verifies old binary hash/revision and original window identities, KWin owner/PID. No broken executable injected; controlled rollback operation not spontaneous-failure handling or crash recovery. Host test still pending. Then native indicator controls, physical multi-monitor/hotplug, visual refinement, performance, HUD last.


## Controlled physical rollback PASS — b97ea54

Archive unityplasma-standalone-live-update-d3KsBqVO.zip 15,605 bytes, SHA256 44304ad02eb2d0c38ea2a303219e2440ddefe8a29655030f1e221f35803d764e, 17 entries, CRC clean, status 0. Shell PID 13003 -> 13855 -> 13985, KWin wrapper PID 8896 and D-Bus owner :1.671 retained, three existing ordinary window IDs/PIDs unchanged (9052,9662,9050). Exact previous revision fb7cc6f and shell SHA256 6f5203b1b7d7e461b672eab567f614fd815478f82dd431330dcf5b11047d933a restored, real readiness and native external tray watcher returned. Controlled rollback operation passed; spontaneous candidate failure/crash recovery still unqualified.

Next native indicators batch: use system DBus NetworkManager and UPower DisplayDevice actual properties with native signal and bounded periodic refresh; audio uses short wpctl queries/operations when installed, bounded five-second refresh (no persistent child in shell service cgroup), actual mute/volume; native Qt QMenu/QAction, QWidgetAction/QSlider/QCalendarWidget anchored to panel; native Qt styles/icons retained. Wi-Fi toggle explicitly user-initiated, not exercised by qualification; no invented service values. Network/battery/audio indicators primary output only, clock calendar all panels. Network status currently coarse; network selection, Bluetooth, power profiles, detailed device/stream menus, brightness, hardware key visual feedback remain outstanding. No live actions from nested harness, native backend only selected real session. Guarded update waits briefly for transient query subprocesses but still refuses any extra cgroup members. Source candidate not compiled locally (Qt development environment unavailable), next `bash update-standalone.sh`, upload live update ZIP and screenshot showing new indicator region; optionally open clock and audio menus for screenshot. Confirm real controls through operator interaction only; no actual Wi-Fi disconnect required. No KWin restart/logout.


## Native indicator startup and shell-only update PASS — 975bb42

Archives unityplasma-standalone-live-update-vz0eyx2a.zip (14,562 bytes, SHA256 80caa09d3be6ad099e4e0e69b57daaf8f2b86759eee3189f508fcf1b7bac51dd, 13 entries) and unityplasma-standalone-login-stage-I5Y2CiOf.zip (58,960 bytes, SHA256 21d290c7916a32e16f37f99f5ffd916e0c8b35952d601ea99c4c6b9c657b9d80, 31 entries) CRC clean, both exit 0. Build compiled new backend and linked release. Shell PID 13985 ->14533; KWin PID 8896 owner :1.671 unchanged; all three original ordinary window IDs and PIDs 9052,9662,9050 unchanged. Actual NetworkManager and UPower data available (network true, battery true); wpctl volume 75%, mute false; release ready, existing tray host registered. No new indicator screenshot or interaction log supplied, so visible battery/icon state, actual menu interaction and dispatch not qualified. Next `bash qualify-standalone-indicators.sh` reads installed native interfaces and KCM/tools without changing settings or restarting services, includes current invocation indicator menu logs. Operator may open new audio/network/battery/calendar menus (no need to change Wi-Fi, volume or battery). Evidence supports next native brightness/power/audio/Bluetooth/settings work; no mock controls. Current rollback qualification remains valid; no extra update or build in this step.


## Native indicator interface inventory and volume interaction — dfe162b

Archive unityplasma-standalone-indicators-Mst9HX0a.zip 7,741 bytes, SHA256 ee14499f132c548b5447e9858d900119ccb952e7bcc93b3e78a44b3a04155f25, four entries CRC clean, exit 0. Runtime logs show actual native network and audio menus opened, volume 75 -> 65 -> 55 -> 85 -> 50, confirmed wpctl volume 0.50. No calendar, battery menu or mute action evidence. Installed PowerDevil 6.7.5 exposes native brightness(), brightnessMax(), knownSafeBrightnessMin(), setBrightness(i), brightnessChanged(i), currentProfile(), profileChoices(), setProfile(s) and change signals; modern per-display APIs also present but flags not qualified. Bluetooth BlueZ object manager present. Power profile daemon reports performance. Exact KCMs kcm_clock, kcm_networkmanagement, kcm_pulseaudio, kcm_powerdevilprofilesconfig, kcm_bluetooth and kcm_kscreen present.

Next candidate extends native battery/power menu with bounded brightness slider (5% or known native safe minimum, whichever higher), real PowerDevil profiles, native Bluetooth adapter state/toggle when exactly one adapter is present, and KIO CommandLauncherJob settings links for verified KCM modules. Native state reads and explicit user-action dispatch only; no changes at startup. Profile and brightness use PowerDevil's confirmed compatibility interfaces, not guessed per-display flags. No device pairing or Wi-Fi selection/password UI here; native settings modules provide detailed controls. Multiple Bluetooth adapters deliberately use native settings rather than ambiguous toggle. No local Qt SDK compilation; host must build and update using `bash update-standalone.sh`. Request power menu screenshot and optional brightness/profile changes only if desired. Native brightness, Bluetooth, profile and settings dispatch unqualified. Next physical multi-monitor/hotplug then visual and interaction refinement, performance and HUD.


## Advanced indicator startup PASS — 70ec7d5

Physical archives unityplasma-standalone-live-update-CUb9C4H2.zip (14,610 bytes, SHA256 d5504224fe35de3e7cd0fe98c2aa1bff65c7a7b9c9acfc72b9f35f09043a2e28, 13 entries) and unityplasma-standalone-login-stage-dCl2RsVY.zip (58,953 bytes, SHA256 f72b5490d8ba42316607083a17352d1d918132ddda2d07365472e29fb6b31b0c, 31 entries) CRC clean and status 0. Native build linked successfully; shell PID 14533 -> 15620, KWin PID 8896 and owner :1.671 plus three ordinary window IDs/PIDs preserved. Brightness 10000 (safe range 500–10000), performance profile, powered Bluetooth adapter, audio 50% unmuted, network/battery available and external tray registered. Native advanced control dispatch and screenshots still unqualified.

Next candidate: native UnityQt handles screen removal by tearing down shell surfaces before Qt migrates them; debounces addition, geometry, DPI and primary-output changes, rebuilding desktop/panel/launcher/Dash surfaces from current screens in the same process. Shared backend objects and D-Bus ownership retained; open shell menus/Dash close during rebuild; no changes to KWin or output settings. Isolated fixed-output tests continue exiting on topology change. If rebuild fails the service's existing recovery applies. Readiness is re-armed only for complete surface sets. Local Qt SDK unavailable; guarded host update required. Optional read-only physical hotplug gate: `python3 tools/qualify-standalone-hotplug.py` after update with an external display available. Checks KWin output geometry, workareas, docks/desktops, shell/KWin PID and KWin owner, and original ordinary window IDs across connect/disconnect; requires extended (not mirrored) output with original outputs retained. Actual mixed-DPI, primary/arrangement changes, output reconfiguration and hotplug not yet qualified. No logout needed.


## Topology candidate startup PASS; physical hotplug deferred — 1f6f994

Physical archives unityplasma-standalone-live-update-n4TPFW8R.zip (14,616 bytes, SHA256 550366464449a3652e053611756bce3ff6f3ee181c7b5bba4dfa909602a03cdf) and unityplasma-standalone-login-stage-9Vq3QIdz.zip (58,919 bytes, SHA256 87d705b5b2fe519a534c3a777c6d809f6978e0ba7b5f2e7d7c6439f314d7bf55) CRC clean, both exit 0. Shell compiled and linked; PID 15620 -> 16216; KWin PID 8896 owner :1.671 and all three original window IDs/PIDs unchanged. Native release ready.

Accidentally run hotplug gate archive unityplasma-standalone-hotplug-id89g33z.zip (1,736 bytes, SHA256 590838473032c8e628c823e16b449f4c07bc99d16882759b90a66a2ae3223263), CRC clean, exit 1 at baseline: eDP-2 1707x1067 at 1.5 scale, docks and desktop match intended geometry, actual KWin workarea 1642.6667x1042.6667 at (64,24). Gate was overly strict about integer workarea; now permits up to one logical pixel rounding and explicitly skips hotplug if no monitor available. Actual captured baseline and negative reservation check passed locally. Operator has no external monitor, defer real hotplug. No test or proof of topology change.

Continue with default launcher shortcuts: native-only resolved application catalog IDs for files, Firefox, terminal and settings; associate exact matching app IDs to their pins to avoid duplicate running tiles; existing task activate/minimize/quicklist behavior; use existing KIO launcher path, no arbitrary command. Isolated mode unchanged. No persistent custom pins, reorder, Trash, overflow or true spread yet. Host build and click/visual qualification pending; screenshot after guarded live update plus optional click on terminal/files. HUD last.


## Native default launcher startup PASS — 0c155bb

Archives unityplasma-standalone-live-update-QSkoFQVl.zip (14,708 bytes, SHA256 aefbf325862fce0e0ea2600b337af7d7f4ecd9de0cdb4324f8f93cc12cf2bc55, 13 entries) and unityplasma-standalone-login-stage-UW7GpzDN.zip (58,817 bytes, SHA256 dc7609df732a2e967c32fff74a00c65b2117024433757c0fa9053a2372a1cdc3, 31 entries) CRC clean, status 0. Shell PID 17012 -> 17799; KWin PID 8896 owner :1.671 and all three ordinary window IDs/PIDs retained. Native release ready; all four exact installed defaults resolved: org.kde.dolphin.desktop, firefox_firefox.desktop, org.kde.konsole.desktop, systemsettings.desktop. No screenshot or click evidence supplied.

Next candidate: shared native-only ordered pin IDs, defaults resolved from installed catalog; persistent `~/.config/unityqt-launcher.ini` written only on explicit change. Right-click running app or Dash application to keep/unlock; right-click pinned icon for Move Up/Down; real app IDs matched to catalog with known default aliases fallback, generic pinned art uses the live tile and native application icon. Overflow scrolls vertically with Dash and Trash fixed. Trash opens Dolphin at trash:/ using native KIO application launcher; no empty/delete operation. Native settings mutations and Trash launch remain disabled in isolated qualification. Legacy fixed pin mode retained. Host guarded build/runtime required (local qmllint wrapper present but executable missing, no Qt SDK). Verify pin/unpin, reorder, restart persistence, Trash open and screenshot; drag reorder, Trash state/empty behavior, native Unity-styled quicklist/focus refinement and true window spread still pending. Hotplug deferred, HUD last.


## Native pin persistence and Trash startup PASS; drag reorder absent — 0c91cc6

Archives unityplasma-standalone-live-update-FErz2xFu.zip (14,792 bytes, SHA256 34c0036412f14346620f21daf4ec676cd23320c6d777f6212c7b0c16bfa9ac38, 13 entries) and unityplasma-standalone-login-stage-PNmgxsbj.zip (58,811 bytes, SHA256 0f7c9160f3033b06d1338db19f23b69f7bd9d4dbf55def98039015c9507e36be, 31 entries) CRC clean and exit 0. Shell PID 18582 -> 19154, KWin PID 8896 owner :1.671 and existing window identities preserved. Startup pin list includes org.kde.contactthemeeditor.desktop appended to four defaults, consistent with persisted pin across shell restarts. Operator confirms Dash pinning and opening Trash. Operator attempted vertical and outward drag reorder, which was not implemented in this candidate; right-click Move Up/Down not independently tested.

Next candidate adds native-only pinned-tile pointer-grab drag: 8 logical pixel movement threshold, vertical drop slot highlighted, source dimmed, edge autoscroll for overflow, drop commits one persisted move (no mutation while dragging, canceled drag no operation, suppress click after drag). Horizontal movement can initiate drag but only vertical position determines order; no unpin-by-drag or desktop drop. Existing quicklist move options retained. Actual drag target JS tested locally for thresholds, limits, scroll offset and inactive state; host Qt build and physical pointer test pending. Test press/drag a pin up/down, release, verify order, then confirm after next guarded update. No logout/monitor needed.


## Physical drag/drop and persisted order PASS — 525d4b5

Archives unityplasma-standalone-live-update-955ujRAG.zip (14,782 bytes, SHA256 1d0d219bd4530be01b4dc380c412cca1a03ab67834f9884bee32d64b2d397735, 13 entries) and unityplasma-standalone-login-stage-PsKcLomR.zip (58,835 bytes, SHA256 7b11b4a0c91791f1f89788e80cdb072678844db81fd0c5a2a66dbae930fd426c, 31 entries) CRC clean, exit 0. Shell PID 19710 -> 20145; KWin PID 8896 owner :1.671 and existing ordinary window identities retained. Operator confirms drag/drop works; startup pin list now places contact theme editor before system settings, confirming changed order persisted. Edge autoscroll and cancellation not independently qualified.

Next native global-menu refinement: title shown at rest, menu shown during panel hover or while popup remains open; isolated gate retains fixed visibility. Full-height top-level menu hit targets, highlight hovered/selected entry and correct underscore mnemonic display; native QMenu style and existing endpoint-generation safety retained. Popup state reflected in QML; separate global-menu open/action-dispatch logs distinguish tray actions. Read-only physical audit script `bash qualify-standalone-global-menu.sh` prompts operator to launch a fresh Qt app, hover panel and use benign Help/About action; archive captures menu endpoint/layout/popup/dispatch evidence with unchanged invocation. Dispatch log alone does not prove application action; operator confirms. Local mnemonic decoding and shell-script syntax checked; native QML/C++ compilation and physical menu rendering/dispatch pending. Hover switching between adjacent open menus, title/window-state fidelity and non-Qt exporters remain unqualified. No logout needed.


## Native global menu physical open/dispatch PASS — c231cf1

Archives unityplasma-standalone-login-stage-FuiVgyoU.zip (58,836 bytes, SHA256 01612b6a8f39e91de2ed08e0c26cadd8e4d658e9e7baf6f39541f009372601ed), unityplasma-standalone-live-update-JHv7VKuO.zip (14,784 bytes, SHA256 a4bc4c67e16cd357af3e95a002db264c77aabdb6f705e29540069181669750a2), and unityplasma-standalone-global-menu-9jrFJ4e6.zip (890 bytes, SHA256 60adafbfb2a3c30799376d7f854a4ed074af8c48cccb9633827406104535c418) CRC clean, status 0. Shell PID 20691 -> 21132, KWin PID 8896 owner :1.671 and original ordinary windows unchanged. Global menu endpoint :1.1587 /MenuBar/2, native ItemsPropertiesUpdated and AboutToShow replies, real ambianceqt QMenu Wayland on eDP-2; two open events for key 5 top 310, two action transmissions (310,320 and 310,319). Actual application-side result and visual title transition not directly confirmed by operator; menu importer and action dispatch proven.

Next candidate: grouped left click invokes native KWin WindowView effect with exact validated ordinary-window UUIDs via org.kde.KWin.Effect.WindowView1 /org/kde/KWin/Effect/WindowView1 activate(as). Reference: https://zeroxoneafour.github.io/kwin_tiling/kwin_doxygen/windowvieweffect_8cpp_source.html (source mirror, not verified host release; confirms service registration and window UUID group mode). Actual installed interface collected by read-only `bash qualify-standalone-window-spread.sh`; no effect loading, shortcuts, KWin changes or process restart. Native-only guarded call, asynchronous reply with timeout; right-click quicklist retained and failed call falls back to same group list. Isolated groups continue existing menu test path. Dash search Down focuses grid; arrows navigate, Enter activates, Shift+Tab returns to search, typing in grid resumes search, Escape closes. Host Qt build/runtime and visible spread/keyboard proof pending. Global Super shortcut and local file search still pending; no KWin modifier settings altered. HUD last.


## Physical WindowView interface and dispatch PASS — 906ebfb

Archives unityplasma-standalone-live-update-3ZJJVnAr.zip (14,620 bytes, SHA256 48691a5b8c78de8337ed486acc54300fbd507a60fcd837738b6ada226436a73b), unityplasma-standalone-login-stage-LQjVr330.zip (58,843 bytes, SHA256 8ec8e8b34abc5d9395fe976d6d8b908651ff8698e0041feb8ca838b8f232237f), and unityplasma-standalone-window-spread-mQYBJBRV.zip (990 bytes, SHA256 69c6a48039661624a39179beb0ecb8c0c7d2477842d23564e10ab53776855765) CRC clean and exit 0. Shell PID 22112 -> 22719; KWin PID 8896 owner :1.671 and original window identities preserved. Actual installed WindowView1 activate(as) introspection matches implementation. Request 1 with two exact windows received successful D-Bus reply. Visual effect and Dash keyboard navigation not directly confirmed by operator.

Next candidate: explicit native-only Applications/Files lenses; Files searches literal case-insensitive filename terms within existing standard Desktop/Documents/Downloads/Music/Pictures/Videos directories under canonical home. GNU find invoked via QProcess argument list (no shell), no hidden subtrees or symlinks, -xdev, query debounce 275 ms, 80-result limit, kill request after 1.5s, old query canceled and stale results guarded. No external search or indexing, no file content reading; file names/paths not logged. KIO OpenUrlJob native open with run-executables and open/execute dialog disabled; only current regular file results with unchanged canonical paths can dispatch. Local GNU find test verified literal wildcard, multiple terms, hidden subtree and symlink handling; audit shell syntax passed. Host Qt build/runtime and actual file open pending; `bash qualify-standalone-file-search.sh` captures result counts and open status only. Shared multi-output file search and Super shortcut still pending; no global shortcut config changed. HUD last.


## Physical local file search and native open PASS — 0978ae6

Archives unityplasma-standalone-file-search-hNBBgN07.zip (641 bytes, SHA256 76b6a3dc975b982f223f27b4dca5aff7d1972c8f88e54b99d556f9cd5d972dc3), unityplasma-standalone-login-stage-XDxbAUYI.zip (58,965 bytes, SHA256 74b0cd84973d0c2dc3fee592e1f2bfca016d8d657aec6a550dc7a74af9676c22), and unityplasma-standalone-live-update-JrPtCT5j.zip (14,784 bytes, SHA256 4e401fc4e3770343123efb12085e1dba6cf6768c836c91516b2765e8104a92db) CRC clean, exit 0. Native C++ built and linked. Shell PID 22719 -> 23525, KWin PID 8896 owner :1.671 and original windows unchanged. File gate captured two nonempty searches and successful native file open; no paths logged. Actual opened application's visual result not separately confirmed.

Next candidate: native-only UnityQt D-Bus shell entry point org.unityqt.Shell /Shell org.unityqt.Shell ToggleDash, plus optional KF6 GlobalAccel development dependency (does not prevent build when absent). Register only an available candidate — bare Meta first, then Meta+Space, then Meta+Alt+Space — under dedicated UnityQt component; verify assigned sequence, remove own shortcut on graceful exit, never steal/reassign existing KDE shortcuts or modify kwinrc. If SDK/service missing or keys occupied, only D-Bus entry remains. Global Dash toggle closes any existing visible Dash or opens on active ordinary window's output, cursor/primary fallback; references current Dash surfaces after topology rebuild. Read-only physical `bash qualify-standalone-dash-shortcut.sh` reports actual registered sequence and tests two keyboard toggles; if unavailable, tests D-Bus toggle only. Shell script syntax checked; native Qt build, key registration and physical recognition pending. If bare Meta already occupied, explicit user-approved reassignment or session-specific routing remains needed. No login or compositor restart. Reference https://api.kde.org/kglobalaccel.html (shortcut availability and registration API). HUD last.


## Physical Dash shortcut PASS (fallback) — 370b04c

Archives unityplasma-standalone-login-stage-3ke6RC9v.zip (58,852 bytes, SHA256 eee0261a1354b6ae7735463a67fb4798df3120fb2f10761ce8b49b08c0c90f4f), unityplasma-standalone-live-update-TdsoW9aA.zip (14,823 bytes, SHA256 3c32e373a8f130a1fbab57937ea4da2d7bae22bc73b94198fcb4e6bdaadd21f9), unityplasma-standalone-dash-shortcut-tYGJvjJS.zip (798 bytes, SHA256 945675f5321948fb29c5f2796b909addbb2ae0abfe6c99b3baacf1e34655373e) CRC clean, exit 0. Shell PID 24388 -> 24837; KWin PID 8896 owner :1.671 and existing windows preserved. Standalone D-Bus entry point registered. Meta+Alt+Space assigned; two successful keyboard-triggered toggles logged. Bare Meta and Meta+Space unavailable or rejected; default candidate not qualified; do not steal existing KDE shortcuts. User-visible Dash toggle not separately described.

Next candidate: native workspace selector above Trash, visible only after KWin desktop state accepted. Async org.kde.KWin.VirtualDesktopManager GetAll (desktops a(iss), current s), native change signals and D-Bus property Set on explicit switch; numbered icon and native QMenu current workspace checkmark. Explicit Add Workspace invokes native createDesktop at end (persists in shared KDE settings); no automatic additions, deletion, renaming or window-moving. Existing launcher windows remain cross-workspace as before; workspace-specific filtering/preferences deferred. Actual KWin API source https://sources.debian.org/src/kwin-x11/4%3A6.7.4-1/src/org.kde.KWin.VirtualDesktopManager.xml and source registration https://zeroxoneafour.github.io/kwin_tiling/kwin_doxygen/dbusinterface_8cpp_source.html. Host compile and physical test pending. Run `bash qualify-standalone-workspaces.sh` after guarded update; if only one workspace, add only if operator chooses. Checks two switch dispatches plus observed state away/back and original desktop ID restoration. Shell script syntax validated locally. No logout or KWin restart; bare Super remains an explicit reassignment decision. HUD last.


## Physical workspace data signature correction — 8e53657

Operator confirms installed revision 8e53657 and three virtual desktops; launcher workspace icon absent. Exact installed `busctl get-property ... desktops` signature is a(uss), three positions 0,1,2; KWin service data present. Native journal logs UNITYQT_WORKSPACE_DATA_INVALID. Previous decoder only accepted a(iss) from reference interface. Correct parser handles both uint and int positions with bounds and retains ID/current validation. No workspace creation or configuration change. Host guarded build and physical switch qualification pending.


## Physical workspace selector and touchpad continuity PASS — 8888554

Archives unityplasma-standalone-login-stage-zDvBwqNH(1).zip (58,945 bytes, SHA256 a2fe1c822c777f5cc778d9e4744b6cc8945a7ffd27a5497c9ff003b3e9247fc9), unityplasma-standalone-live-update-vPkTV4oQ(1).zip (14,812 bytes, SHA256 416bb7e7e14b50c104f99fa5760177102e09c7e11eec84e2af4ef2beebc06c6e), unityplasma-standalone-workspaces-xs9GTlmY.zip (1,786 bytes, SHA256 55b39d5996e9b486f1d6845c4329bcfb83487a58741a3b1b37f6a2914493071f) CRC clean, exit 0. Native build linked; shell PID 25759 -> 26320, KWin PID 8896 owner :1.671 and existing windows retained. Actual three desktops read; two explicit native switch replies and 2 -> 3 -> 2 state transitions; original desktop ID restored. Operator confirms selector works and native touchpad switching unaffected. No desktop added.

Next indicator refinement: active NetworkManager connection name and wireless strength (async primary ActiveConnection/SpecificObject, generation guard, numeric strength icon; no network names in logs), positive native UPower time-to-empty/full estimates, connected BlueZ device aliases in menu (only count logged), on-demand wpctl default audio source volume/mute controls distinct from playback. No microphone recording or changes on startup; no automatic network/device/power changes. Native detailed settings remain available. References: https://networkmanager.dev/docs/api/latest/gdbus-org.freedesktop.NetworkManager.Connection.Active.html ; https://networkmanager.dev/docs/api/latest/gdbus-org.freedesktop.NetworkManager.AccessPoint.html ; https://upower.freedesktop.org/docs/Device.html ; https://bluez.readthedocs.io/en/latest/device-api/ ; https://manpages.debian.org/testing/wireplumber-doc/wpctl.1.en.html . Host build and new details/controls physical verification pending; `bash qualify-standalone-indicator-menus.sh` read-only interaction capture, no settings changes required. Shell script syntax checked. Wi-Fi selection/password, Bluetooth pairing, detailed stream/output routing remain native KCM tasks; bare Super not reassigned. HUD last.


## Physical native indicator detail qualification — b8b0ac2

Archives unityplasma-standalone-login-stage-Z0YrmFd3.zip (58,974 bytes, SHA256 047bb93da523f4ee09dcaf77b9d32a1e855de7720c7f7ce81be1a4eb4237467c), unityplasma-standalone-live-update-TEIJnCME.zip (14,844 bytes, SHA256 a62517f08a4bae03f14c83ecc8e5b1630c95d74f31a6187d438a65cc78c7e18b), unityplasma-standalone-indicator-menus-FEojb13C.zip (962 bytes, SHA256 4608ab0f2ba626ab3f96d381f82bf383163bc6dbdc6724d1b8b7e62623bdfa6e): CRC clean, exit 0, native compile succeeded. Shell PID 26320 -> 27004; KWin PID 8896 owner :1.671 and existing windows retained. All five indicator menus opened. Native Wi-Fi strength updates, playback volume changes and capture mute toggles recorded. Bluetooth adapter powered, no paired-device connection exercised. Battery state available; estimate presentation and power actions not independently tested.

Next visual refinement candidate: native desktop right-click background chooser, explicit local picture selection/clear saved only to UnityQt desktop configuration; missing or unreadable configured image falls back to solid desktop instead of blocking release readiness. Conservative image-derived launcher tint, not a claim of reference color algorithm. Existing nested strict wallpaper gate remains. No bundled/default image selected and existing Plasma settings untouched. Host compile, menu, picture persistence and visual checks pending. Multi-monitor physical check deferred, no external monitor; bare Super requires conflict decision; performance and HUD remain.


## Physical native wallpaper selection PASS — 4cefa07

Archives unityplasma-standalone-login-stage-iPz4Iw7h.zip (58,989 bytes, SHA256 8fb5d950eb4c07acb4987c131b2cb8d8b783f47802830ffb49ad748b0b349b85), unityplasma-standalone-live-update-iSRc1XJa.zip (14,905 bytes, SHA256 8fba2b483432a2f11ea6b73b9ac36ee7155eee151da6d8747ba89a5bd8195c8d), unityplasma-standalone-wallpaper-IZOYOGRr.zip (534 bytes, SHA256 22c0c9a1e354473c8f2e3607b470a4b2661a3334e2995642009f514d17509c29): CRC clean and all exit 0. Shell PID 27004 -> 28180, KWin PID 8896 owner :1.671 and existing window identities retained. Native desktop menu opened, selected image state true tint #3a3e4a and image ready. Operator confirms wallpaper and launcher color changed. Persistence across update and missing-image fallback not physically checked yet.

Next visual candidate: use the selected wallpaper tint in Dash as a near-opaque backdrop; existing default retained without a wallpaper. No live blur or additional texture allocation. Native launcher pin display-name/active window hover tooltips, suppressed during dragging and quicklist use; unchanged legacy preview behavior. Wallpaper controller lifetime now also encloses Dash views. Host build and visual checks pending.


## Wallpaper persistence and Dash tint visual confirmation — 165ff89

Initial live update archive unityplasma-standalone-live-update-khjbYQ5f.zip (315 bytes, SHA256 4ae53532bf9649894bb6385fad128091710ad15b9eb62df12f8b0f1abfcfab56), CRC clean, exit 1 before staging/stop, shell PID remained 28180 and KWin PID 8896 owner :1.671. Later user status showed single shell process in cgroup; retried update. User screenshot image(2).webp shows selected wallpaper retained and Dash matching blue-grey tint; later retry archive not supplied, hover tooltip not separately verified.

## Native launcher action reuse

Operator requests default bare Super with no separate shortcut entry or reinvention. Actual host kglobalshortcutsrc [plasmashell] activate application launcher=Meta\\tAlt+F1,Meta\\tAlt+F1,Activate Application Launcher; older widget action Alt+F1; temporary separate ToggleDash=Meta+Alt+Space. ModifierOnlyShortcuts/Meta not explicitly configured. KDE upstream ShellCorona registers the application launcher using QAction and KGlobalAccel default Meta and Alt+F1 (https://github.com/KDE/plasma-workspace/blob/master/shell/shellcorona.cpp). Replace the separate UnityQt shortcut with the same existing component+action identity only in the native standalone session, and refuse if Plasma shell bus owner exists. KGlobalAccel Autoloading retains existing user configuration, including disabled or customized bindings; for a missing native action use stock default keys. QAction destruction marks the action inactive instead of unregistering its persisted shortcuts (https://api.kde.org/kglobalaccel.html ; https://github.com/KDE/kglobalaccel/blob/master/src/kglobalaccel.cpp). No Plasma process, widgets, panels, key listener, shortcut stealing, or kwinrc edits. Temporary old binding removed by previous runtime's normal graceful teardown; no manual config deletion. Host compile, actual Meta toggles and preservation of standard entry pending; ordinary Plasma-login return not yet physically qualified. Run guarded update then existing shortcut qualification.


## Native Super qualification PASS — 725b39a

Archives unityplasma-standalone-login-stage-7O25gYaQ.zip (58,934 bytes, SHA256 2a82bf2af6ac750232abefa8a6a83151bb76a5aa418d2bf0e703bc05effb81ad), unityplasma-standalone-live-update-hNgIwtPk.zip (14,974 bytes, SHA256 60c800cd9f7b13eb57e085b26f70dc42261eefbf28c446c3c98cdaf63c0718f6), unityplasma-standalone-dash-shortcut-vPs9zYx9.zip (1,266 bytes, SHA256 858ef169130269868727082b42202f3499994779cffa64e1589811fa55dc3eed): CRC clean and all exit 0. Native build linked; shell PID 29262 -> 30067, KWin PID 8896 owner :1.671, ordinary window identities retained. Existing native plasmashell / activate application launcher action registered Alt+F1 and Meta, reported Meta. Four successful keyboard-triggered Dash toggles. Saved native binding byte-identical before/after qualification (Meta\\tAlt+F1,Meta\\tAlt+F1,Activate Application Launcher). Physical visual confirmation and stock Plasma return remain separate; no extra key listener. 

Next performance baseline: no runtime code change; read-only /proc measurements of shell and KWin separately over 10-second idle and 10-second Dash-visible intervals with two-second Dash settling. Native D-Bus toggle temporarily opens/closes Dash; operator starts with Dash closed. CPU reports percentage of one logical core; RSS/PSS in KiB (RSS fallback if PSS unavailable), marker counts only, no journal message payload. Process identity and invocation stable assertions. No claims about GPU, whole session RAM, or comparison to Plasma. Multi-monitor physical test remains deferred; HUD last.


## Physical performance baseline — 725b39a

Archive unityplasma-standalone-performance-vxcExTZt.zip (676 bytes, SHA256 d36f4dc6726e838321b3ffe028cc56e930d3b38cb5769e976f83cc0b657fc5d5) CRC clean, exit 0. 16 logical processors; 10.017/10.019 second samples. Shell PID 30067, idle 0.30% and Dash-visible 0.50% of one CPU core, RSS 307436 KiB and PSS 157702 KiB unchanged across both. Reported KWin unit MainPID 8896 RSS 20144 KiB and PSS 2170 KiB, no observed CPU tick delta; this could be a launcher rather than compositor, so do not treat it as total compositor resource use. Journal idle six menu fetches and four tray fetches, Dash five tray fetches; boundary buckets can include transitions. No stock Plasma, GPU, latency, long-duration or whole session comparison. No performance regression claim or optimization needed from this short shell CPU sample alone.

## Initial HUD candidate

Retain native global D-BusMenu backend and existing overlay window; no new exporter, input listener, app automation or Plasma dependency. HUD displays enabled visible leaf actions already exported by the active ordinary window with menu breadcrumb, search, pointer and keyboard selection. Target pinned only while layer-shell focus leaves no active ordinary window and exact live window/endpoint still matches; changed active endpoint invalidates search. Dispatch uses existing generation-checked menu event and revalidates item path and label. No speculative traversal of lazily populated menus; unavailable/unexported actions excluded. Native KGlobalAccel action SearchApplicationMenus attempts a free Alt key only, autoloads user assignment, registers no conflicting fallback; D-Bus ToggleHud/HudShortcut entry point. No change to Super native launcher routing. Host compile and physical tests pending, first use a benign About command. Multi-monitor physical testing and deeper visual refinement remain deferred.
Run `bash qualify-standalone-hud.sh` after guarded update; actual About dialog must be confirmed by operator.


## Live-update guard correction

Three HUD update attempts aborted before staging, each 315-byte archive containing only before.txt and exit-status 1; shell PID 30067, KWin PID 8896 owner :1.671. Operator's service-group inspection shows exactly shell plus two KDE KF6 kioworker processes (33073 and 33087, installed /usr/lib/x86_64-linux-gnu/libexec/kf6/kioworker). Existing single-PID guard falsely rejected long-lived native helper workers. Permit only the exact shell PID and KIO worker executable at canonical KF6 system location, owned by root and not user-writable, with same-user process owner and dpkg ownership. No process-name-only exemption, no manual kill, arbitrary or independently launched app children still block. Guard logs numeric helper or blocked PIDs and command names (not arguments); bounded wait increased to six seconds for transient helpers. Existing window identity, KWin ownership, rollback and release-ready gates remain. Operator should close any shell-owned file picker before restarting; native file jobs in the shell service may be interrupted by the restart. Host test pending.


## HUD dispatch and shell-only update PASS — e830b63

Archives unityplasma-standalone-login-stage-Y6yxxCs3.zip (58,998 bytes, SHA256 d31d0d7356efee719ffa42d9b8dbce52ed01a0f27ea9eb8458102b1827b12b50), unityplasma-standalone-live-update-W0SZU9rf.zip (15,234 bytes, SHA256 3908e99abd1a74425ec57dc8d746d13b7c3538f9baef0fd87e99d79a5e2ad569), unityplasma-standalone-hud-sIbXQMmZ.zip (808 bytes, SHA256 8469b0659e50705025dbcae050ba1db5e8f09cd2b3d3c9d9db4354f7fcd49ccc): CRC clean and all exit 0. Native HUD build linked. Shell PID 30067 -> 34476, KWin PID 8896 owner :1.671 and ordinary window identities retained; wallpaper ready. KIO guard reported no helpers at both stop checks, so successful transaction does not yet physically exercise helper exemption. HUD registered Alt, captured active window key 4 with 139 exported actions; one keyboard-triggered HUD toggle and one native menu action sent through existing global-menu path (66,75). Actual application dialog not independently confirmed by uploaded evidence. Search only covers currently exported enabled leaf actions.

Next final in-session smoke: `bash qualify-standalone-release-smoke.sh` (no build, restart or install). Verify native Super/Alt, Alt+Tab isolation, touchpad workspace continuity and wallpaper; preserve window identities and session PIDs while sampling the same invocation, request operator confirmation including previous About dialog. This is an integrated single-monitor smoke, not full distribution release qualification. Deferred: physical multi-monitor, ordinary Plasma return/clean login/logout, longer performance baselines and any operator-defined visual refinements. No production-readiness claim.


## Integrated physical smoke: one defect — e830b63

Archive unityplasma-standalone-release-smoke-AyDqtHQa.zip (2,058 bytes, SHA256 c0fc2e0b2dd79018e4440ff7c765203a8e490c466397423c415145fa9bc0b93e), CRC clean, exit 1 due operator response describing a specific defect rather than exact yes. Operator explicitly confirms HUD About dialog opened and all other smoke checks worked. Session shell PID 34476, KWin PID 8896 owner :1.671, no plasmashell owner, native Meta/Alt preserved; logged shortcut pairs and another HUD menu dispatch. Dash and HUD incorrectly remain visible when changing virtual desktops, especially hazardous for contextual HUD actions. 

Correction candidate: close visible Dash and HUD overlays immediately on existing native KWin VirtualDesktopManager currentChanged signal, with validated changed desktop ID fallback in async snapshot. On HUD closure end pinned menu target; no new polling, key bindings, gestures, desktop changes or KWin config. Current desktop metadata changes do not dismiss unless actual desktop ID changes. Physical test via normal touchpad switching for both overlay modes, return to original desktop; host compile and qualification pending.


## Overlay desktop dismissal PASS — fe76caf

Archives unityplasma-standalone-login-stage-HFgLL5Te.zip (58,982 bytes, SHA256 a5cf56c9791b461e289664a0a6837fd30253c4d558beea4d0c17e01391561377), unityplasma-standalone-live-update-nEi8W8WG.zip (15,237 bytes, SHA256 1311b491c47d7eee3dbc7abf679115c9677516c7b88d56cae19abb9e7a2dd1d8), unityplasma-standalone-overlay-desktop-pXHF4aT0.zip (744 bytes, SHA256 abd84f7c09292612fc4852f9cd8856f7cf65dc243bf2546d676a14ae2bdc8d77), CRC clean and all exit 0. Duplicate integrated smoke upload SHA-256 c0fc2e0b2dd79018e4440ff7c765203a8e490c466397423c415145fa9bc0b93e identical to previous report, not a new test. Host compile and guarded update passed; shell 34476 -> 35517, KWin PID 8896 owner :1.671, ordinary window identities preserved. KIO workers absent at both guard checks. Targeted test logged one Dash and two HUD dismissals, three native 2 -> 3/1 -> 2 transitions; original desktop restored, operator yes. This resolves the only operator-reported issue in the previous integrated smoke. No active runtime change in this documentation checkpoint.
