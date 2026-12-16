# Development workflow — current phase

Read [AGENTS.md](../AGENTS.md), [status](status.md), [handoff](handoff.md), and [roadmap](roadmap.md). The standalone Qt single-monitor functional baseline is now in main; subsequent engineering should use coherent candidate branches and explicit approval to merge.

1. Inspect current installed evidence and exact installed KDE API; use the existing working backend rather than duplicating it.
2. Make bounded coherent commits; use expected previous branch SHA, verify committed files and current head.
3. For a runtime change, issue one copy-paste command from the active UnityQt session: `cd ~/Projects/UnityPlasma/source && git pull --ff-only && bash update-standalone.sh` plus focused qualification if needed. Close shell file dialogs, keep existing app windows open. Never modify the live stock Plasma session or restart KWin. Do not bypass the service-group guard. Changes to the login route (`start-session`) or the session KWin plugin are not shell updates: they go through `login-maintenance-standalone.sh` (owned root only, atomic, no service control) and take effect at the next controlled logout/login; the live transaction refuses a changed `start-session` until then.
4. Review ZIP CRC, revision, exit status, relevant output and PNGs. Differentiate dispatch from actual user-visible result, fixture from nested/host results, and one successful run from full release readiness.
5. Keep the living status and evidence index updated. For docs-only commits, do not request a build. Record known limitations rather than re-running unrelated gates.

Use native Qt styles, owner/user settings and original licensed inputs where appropriate; no fidelity percentage without matched reference evidence. Test external output only when available. Stock Plasma fallback requires explicit operator-controlled logout. HUD implemented; next work listed in roadmap.

---

## Historical record — superseded where inconsistent

The material below is preserved as dated evidence. Do not execute old commands or interpret old pending/pass statements as current status. See [current status](status.md).

# Development workflow and current phase

Current source of truth: [status](status.md), [roadmap](roadmap.md), [handoff](handoff.md), and [evidence index](evidence-index.md). Read these with [AGENTS.md](../AGENTS.md). This checkpoint supersedes earlier phase-specific pending lists, while preserving the complete historical notes below.

The functional shell baseline now exists: native panel and launcher, window state/actions, native global menu (one known compatibility failure), tray/clock, Dash application catalog, guarded session actions and two same-scale nested outputs. Interactive preview startup and historical wallpaper captures passed at their recorded revisions; physical input acceptance remains outstanding. Follow the operator-defined [appearance policy](appearance-policy.md). Development advances to preview-driven historical visual refinement and remaining interaction gaps, alongside mixed-DPI qualification, then production readiness. HUD is last. No main merge, host install, or historical fidelity claim.

## Historical phase log (retained verbatim)

### Phase 1: panel baseline
The operator confirmed nested KWin can launch Plasma on Kubuntu 26.10. Existing nested session is not a production desktop. Use fresh XDG config/data/cache and private D-Bus for future integration. Do not modify host panels. Native panel loading and the five-scale software background fixture have passed; complete desktop and historical VM qualification remain pending.

Reference: https://archive.ubuntu.com/ubuntu/pool/main/u/unity/ ; exact package 7.4.5+16.04.20190312-0ubuntu1. Acquisition script checks the SHA256 values advertised by the downloaded .dsc over HTTPS, extracts using dpkg-source and inventories panel assets/source. This is not independent signature authentication; record dsc hash for review. Historical Unity VM screenshots, light-themes version, icon/font provenance and pixel measurements are still required before tuning. Do not commit downloaded archives or historical artwork without license review.

PanelSurface.qml is shared between the native containment entry and the stand-alone Qt Quick probe. The 24 logical px height, title inset and gradient colors are source-derived. Font settings and title rendering remain trial parameters. Text/clock/indicator shapes are static fixture data, not working menu or tray. No original assets copied yet. The first evidence gate checks actual rendered nonuniform pixels, dimensions, effective DPR and PNG output; no historical accuracy assertion. Difference-map gates will be added after matched historical images are acquired. Offscreen software capture does not qualify Wayland accelerated rendering or containment behavior. Native package metadata and entry were loaded in the disposable nested session; no production installation. Next: inspect historical source and evidence, replace provisional rendering with sourced values, validate nested containment sizing/placement, then connect native window state and indicators.

Plan: top panel → left launcher → global menu/window controls → launcher tasks/quicklists → indicators → Dash → mixed-output tests → HUD. Keep existing AmbianceQt, AirClassic and Chromium repositories read-only.

### Phase 2: launcher baseline
See docs/panel-phase-results.md and docs/launcher-baseline.md. The current panel candidate is retained without further changes. Launcher artwork and original code must be examined before assigning visual fidelity; first native launcher test is a fixed-layout prototype.

### Phase 3: live window backend
See docs/launcher-art-results.md and docs/window-backend.md. Launcher rendering fixture is usable, though not historical-fidelity qualified. Advance to native window tracking before implementing integrated controls and functional launcher tasks. Use qualify-window.sh for the focused native test; do not rerun the unchanged launcher and background matrices unnecessarily.

### Phase 4: launcher actions
See docs/live-task-results.md and docs/pinned-launch.md. Native task dispatch and window control regression passed. Focus on stopped pins, followed by grouping/quicklists and global menu integration. Historical icon and wallpaper fidelity remains open.

### Phase 5: global menu
See docs/group-results.md and docs/global-menu-baseline.md. Grouping, quicklist selection/quit and stopped-pin regression are qualified at development level. Use Plasma's stock global-menu applet as a fixed child of the custom panel, not a separate panel or generic widget layout. First verify real native menu labels and teardown, then validate popup action dispatch and recreate historical styling.

### Phase 6: indicators
See docs/menu-export-checkpoint.md and docs/indicator-baseline.md. Top-level property-only menu rename remains failed; initial export, structural updates and teardown verified. Do not patch installed Qt or KWin. The next combined test keeps the strict menu gate and independently exercises the live clock and fixed native tray. No system session actions implemented yet.

### Phase 7: Dash application surface
See docs/indicator-results.md and docs/dash-baseline.md. Live clock and native tray lifecycle passed; original menu rename still fails despite correct exported label and working protocol action, so keep strict menu qualification separate. Begin Dash with native installed-app catalog, local name/description matching and native launch. Historical lenses, layout, animation, overlay behavior and file search remain pending. No HUD yet.

Dash first functional pass recorded in docs/dash-results.md. A query-dependent content-width defect was not detected by the original gate; correct content geometry and require independent background-inclusive PNG checks before proceeding to session controls and mixed-output qualification.

### Phase 8: session controls
Dash geometry and background-inclusive image gates passed; see docs/dash-geometry-results.md. Add capability-gated session menu using KDE SessionManagement. All nested qualifications replace the actual native action dispatcher in the disposable staged package; never exercise real power/session actions in nested KWin. See docs/session-controls.md. Next: combined desktop geometry and multi-output qualification, then historical visual refinement and HUD last.

### Phase 9: two-output qualification
See docs/session-results.md and docs/output-baseline.md. Session menu routing qualified with safe interception. Test two nested KWin outputs using exact 6.7.5 output-count option, one custom panel/launcher pair per screen and native task model screen filtering. Independent QScreen geometry and PNG gates. Mixed-DPI and physical outputs remain distinct gates.

First two-output test: see docs/output-first-results.md. Both output pairs rendered and the active fixture appeared only on WL-0. The original checker compared integer QScreen DPR against fractional PNG dimensions and trusted Wayland client global coordinates; replace these assumptions with a read-only nested KWin dock geometry/scale snapshot and independently reported fixture QWindow DPR. No production changes in this diagnostic patch.

Second two-output run passed, see docs/output-results.md. Both outputs at 150% scale with compositor-verified dock placement, and the fixture appeared on the second output this time. First and second output activity were observed in separate runs, not a window transfer test. Add an interactive preview command before further visual work: bash preview.sh. Fresh private XDG and D-Bus, one nested window, fixed panel and launcher, appmenu and tray, intercepted session dispatch, disposable persistent Qt menu fixture. No installation. Ordinary apps and system tray services are not VM isolated; avoid host-affecting controls or opening personal data. Preview startup/shutdown and pointer use remain host-untested. Mixed-DPI, hotplug, workarea, visual fidelity and HUD remain pending.

Current milestone: ed99acd7 alternate shell gate passed. Experimental registration and physical qualification are next; see experimental-install.md.

Operator correction: same-account direct login and live shell-only update required; dedicated-account registration retired. See same-account-session.md; next nested reload gate.

Namespace attempt at 3bbd093 failed bytewise stock comparison; recover disposable configuration before further changes. See same-account-session.md.

Operator confirmed standalone architecture; docs/standalone-architecture.md supersedes previous hosting decisions. First independent edge surface gate, no installed changes.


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
