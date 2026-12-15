# Remaining work and acceptance gates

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
