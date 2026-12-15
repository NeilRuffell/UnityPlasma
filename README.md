# Evidence and design document index

These are historical checkpoints, not current status assertions. They are retained unchanged to preserve provenance, failed attempts, original measurements and prior decisions. Consult [status.md](status.md) for present status and [roadmap.md](roadmap.md) for the continuation order.

| Area | Existing records |
|---|---|
| Panel reference and typography | [panel-baseline-results](panel-baseline-results.md), [native-panel-results](native-panel-results.md), [panel-theme-results](panel-theme-results.md), [panel-raster-results](panel-raster-results.md), [panel-background-qualified](panel-background-qualified.md), [panel-typography-results](panel-typography-results.md), [typography-candidate](typography-candidate.md), [panel-phase-results](panel-phase-results.md) |
| Launcher artwork | [launcher-baseline](launcher-baseline.md), [launcher-art-baseline](launcher-art-baseline.md), [launcher-art-results](launcher-art-results.md) |
| Window tracking and controls | [window-backend](window-backend.md), [window-controls](window-controls.md), [controls-results](controls-results.md) |
| Launcher tasks, pins, groups | [live-launcher](live-launcher.md), [live-task-results](live-task-results.md), [pinned-launch](pinned-launch.md), [pin-results](pin-results.md), [group-quicklist](group-quicklist.md), [group-results](group-results.md) |
| Menu | [global-menu-baseline](global-menu-baseline.md), [global-menu-first-results](global-menu-first-results.md), [menu-export-results](menu-export-results.md), [menu-export-checkpoint](menu-export-checkpoint.md), [indicator-results](indicator-results.md) |
| Indicators | [indicator-baseline](indicator-baseline.md), [indicator-results](indicator-results.md) |
| Dash | [dash-baseline](dash-baseline.md), [dash-results](dash-results.md), [dash-geometry-results](dash-geometry-results.md) |
| Session | [session-controls](session-controls.md), [session-import-results](session-import-results.md), [session-results](session-results.md) |
| Outputs and preview | [output-baseline](output-baseline.md), [output-first-results](output-first-results.md), [output-results](output-results.md), [preview results](preview-results.md) |

## Focused host commands

From repository root after fast-forwarding the candidate branch: bash qualify-reference.sh (background/typography); bash qualify-launcher.sh (art); bash qualify-window.sh; bash qualify-controls.sh; bash qualify-tasks.sh; bash qualify-pins.sh; bash qualify-groups.sh; bash qualify-menu.sh (known strict failure); bash qualify-indicators.sh (separate indicator and menu statuses); bash qualify-dash.sh; bash qualify-session.sh; bash qualify-outputs.sh. Run the gate appropriate to changed behavior, not every test on every patch. Each qualification outputs a ZIP in the home directory. Inspect original archive, not just past summaries. Preview uses `bash preview.sh` and writes `~/unityplasma-preview-*.zip` on exit, including the nested desktop capture attempt, geometry, logs and provenance. See [preview evidence](preview-evidence.md).

`bash qualify-xenial-reference.sh` collects authenticated historical package inventory into `~/unityplasma-xenial-reference-*.zip`; payloads remain in the disposable local sandbox. No installation.

See [Xenial inventory first result](xenial-inventory-first-results.md) and [second result](xenial-inventory-second-results.md) for earlier failures; [successful third result](xenial-inventory-results.md) records the authenticated package versions, hashes and first isolated appearance candidate.

[Wallpaper results and typography candidate](xenial-wallpaper-results.md) remains historical; [appearance policy and font results](appearance-policy.md) supersede historical font/icon integration as release work.

## Reference provenance

Unity source package 7.4.5+16.04.20190312-0ubuntu1, https://archive.ubuntu.com/ubuntu/pool/main/u/unity/ . Pinned SHA256: dsc 515fed27408feb5f57b7d1c3e89c0171d2b1b5f8ccd8cb7b19c32bad8b0af43d; orig tar.gz 8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150; diff.gz ccaf56725aeab930f669649b8f1b7985e8182641333291a7ccf7779e24732182. Theme light-themes_14.04+16.04.20160415-0ubuntu1_all.deb observed SHA256 2da7394bdf41800004feb9d452d2a8370d98def7d279187188e12655e43f8887. Original package signature independently unverified. Cache reference/cache; acquisition/export/staging scripts verify pinned input hashes, export source/assets and preserve licensing. No downloaded historical artwork committed without license review. Use original Unity reference rather than a modern reinterpretation.

[Experimental session scope and alternate shell gate](session-scope.md): `bash qualify-login-shell.sh`.

[First alternate shell result and audit correction](login-shell-first-results.md).

[Alternate shell success and experimental installation](experimental-install.md).

[Same-account direct login and reload qualification](same-account-session.md): `bash qualify-reload.sh` (candidate, not yet host-tested).

[Reload result at 11262ad and main-config candidate](same-account-session.md).

[First namespace gate failure and recovery procedure](same-account-session.md).

[Recovered namespace diagnostic and migrated-profile regression](same-account-session.md).

[Migrated-profile retry and second-shutdown crash](same-account-session.md).

[Recovered second-shutdown configuration and Mesa stack](same-account-session.md).

[Full namespace gate and same-account login candidate](same-account-session.md).

[First same-account physical login evidence and architecture concern](physical-login-results.md).

[Standalone architecture and first independent surface gate](standalone-architecture.md) — pending host qualification.

[First standalone build and readiness failure](standalone-architecture.md).

[First independent surface pass and restart candidate](standalone-architecture.md).

Standalone restart passed at 07b575c; next `bash qualify-standalone-tasks.sh` (nested only).

Standalone task gate rejected libtaskmanager's Plasma dependencies. Direct authorized Wayland window protocol candidate; retry `bash qualify-standalone-tasks.sh`.

Direct Wayland backend compiled at 3004caf; authorization declaration corrected for next `bash qualify-standalone-tasks.sh` run.

Standalone window management passed at 02f600c. Next `bash qualify-standalone-dash.sh` (nested only).

Standalone Dash passed at b12f537. Next `bash qualify-standalone-desktop.sh` (nested only).

Independent desktop backgrounds passed at e7209fe. Next `bash qualify-standalone-menu.sh` (nested only).

Standalone menu gate compiled but native exporter was disabled at 89c5a2e; retry `bash qualify-standalone-menu.sh` with guarded registrar discovery ownership.

Direct menu import passed at 843af6e. Next `bash qualify-standalone-tray.sh` (nested only).

Standalone tray registration/model gate failed at 12e7ebf; retry `bash qualify-standalone-tray.sh` with corrected registration and QML model.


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
