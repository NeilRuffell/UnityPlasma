# UnityPlasma

UnityQt: standalone Unity 7 shell target using Qt 6 and unmodified KWin Wayland; previous Plasma-hosted implementation retained as legacy checkpoint. Private development project; not a separate compositor or a new desktop stack. Historical target: Ubuntu 16.04 Unity 7.4.5, package `7.4.5+16.04.20190312-0ubuntu1`.

## Current status

Development preview available. Dedicated panel and launcher, native window controls and tasks, grouped quicklists, global menu, system tray, clock, searchable application Dash and session menu are implemented at baseline level. Two same-scale nested outputs passed geometry and task tests. Global menu property-only rename remains a known compatibility defect. Exact historical fidelity, physical interactions, mixed-DPI/hotplug, installation and resource benchmarking are not complete.

## Interactive preview

From the existing checkout on Kubuntu 26.10:

```bash
cd ~/Projects/UnityPlasma/source && \
git pull --ff-only && \
bash preview.sh
```

Use the development/panel-baseline branch. No sudo or host installation. A disposable Qt menu application opens automatically; close it or reopen it from the Dash by searching UnityPlasma Preview Test. Close nested KWin or use Ctrl+C to exit. Preview mode uses a single nested window, fresh XDG paths and private D-Bus. Session-menu dispatch is intercepted. This is not a VM/security sandbox: ordinary apps and native tray services can affect the host. Do not exercise host-affecting controls or use personal data in the preview. Preview startup capture passed at d1ef465; see [preview results](docs/preview-results.md). Preview attempts one startup screenshot inside nested KWin and writes an evidence ZIP on exit. Keep the disposable fixture visible initially. Capture failure does not block interaction. Startup/exit and physical pointer acceptance still require operator evidence. Review the archive before sharing.

For the first historical appearance candidate, use `bash preview.sh --xenial-wallpaper`. This stages the authenticated original Xenial default wallpaper in the disposable nested desktop only; the ordinary preview remains available. See [inventory results](docs/xenial-inventory-results.md).

The original wallpaper is an optional customizable default. Ubuntu fonts may be initial defaults if installed already; live shell fonts and application icons follow native settings. Historical pinned font staging (`--xenial-fonts`) remains a known-failing reference experiment only. See [appearance policy](docs/appearance-policy.md).

## Development

Read [AGENTS.md](AGENTS.md), [handoff](docs/handoff.md), [current status](docs/status.md), [roadmap](docs/roadmap.md), [development log](docs/development.md) and [evidence index](docs/evidence-index.md) before editing. Focused qualification scripts create a ZIP with revision, logs, independent assertions and PNG captures. Historical source-derived reference tests use pinned upstream artifacts, not claimed original desktop captures. The main branch is intentionally untouched; development is on `development/panel-baseline`. No stable deployment or merge without approval.

## Experimental login-session development

`bash qualify-login-shell.sh` tests a distinct native shell package in two disposable nested outputs without registration or host layout changes. See [agreed scope and qualification](docs/session-scope.md). Physical login and installation remain unqualified.

Dedicated-account registration is retired. The operator requires direct login as the existing user and in-session shell-only updates. See [same-account session](docs/same-account-session.md). Run `bash qualify-reload.sh` to test nested shell reload; no host installation.

Nested reload passed at 11262ad. Next `bash qualify-config-namespace.sh` (no installation); see same-account-session.md.

First namespace gate failed; diagnostic recovery (no new nested windows): `python3 tools/recover-config-namespace.py config-namespace-EkaTwJ4T`. See same-account-session.md.

Diagnostic recovered; retry `bash qualify-config-namespace.sh` with a migrated stock profile containing explicit opposing floating values. See same-account-session.md.

Latest namespace gate: first-exit isolation/reload pass, second shutdown crash. Recover diagnostics with `python3 tools/recover-config-namespace.py config-namespace-WSZ2sUdc`; no new nested windows.

Recovered configuration and crash diagnostics: saved profiles unchanged; Mesa rendering fault during termination. Retry `bash qualify-config-namespace.sh` with graphics logging; see same-account-session.md.

Full nested namespace/reload gate passed at f76bba3. Same-account experimental installer: `bash install-session.sh`; first direct login and physical check still unqualified. See [same-account session](docs/same-account-session.md). No separate account or conversion script.

First same-account physical login and layout audit passed at 4b0c1ff. [Physical results and panel/widget architecture concern](docs/physical-login-results.md). Current alternate plasmashell remains a checkpoint, not a standalone shell.

**Authoritative target:** [standalone architecture](docs/standalone-architecture.md). No plasmashell or stock widgets in final session. First independent surface gate: `bash qualify-standalone.sh` (no installation).

First standalone gate compiled; runtime readiness failed before captures. Retry `bash qualify-standalone.sh` with corrected compositor scaling and diagnostics. No installation.

Independent edge surfaces passed at 5e8c568. Next `bash qualify-standalone-reload.sh` (nested only; no installation).

Standalone restart passed at 07b575c. Next bash qualify-standalone-tasks.sh. No installed changes; task backend is KDE library, no applet host. See standalone-architecture.md.

Task gate 9e817e9 stopped at dependency guard; libtaskmanager loads libPlasma/libPlasmaActivities. Replace with direct version-13 KWin window protocol, private authorization desktop entry, keep guard. Retry bash qualify-standalone-tasks.sh. No installed changes.

Direct protocol build passed at 3004caf; KWin denied interface. Correct trailing semicolon in X-KDE-Wayland-Interfaces (KConfig comma-list syntax), retain strict guard and no bypass. Retry bash qualify-standalone-tasks.sh. No installed changes.

Direct standalone task gate passed at 02f600c. Next bash qualify-standalone-dash.sh. Independent Dash and native KService/KIO candidate; launch fixture only; no physical deployment.

Standalone Dash gate passed at b12f537; next bash qualify-standalone-desktop.sh. Independent background layer, disposable wallpaper config, preserve current installed session. No host preference changes.

Independent desktop background gate passed at e7209fe. Next bash qualify-standalone-menu.sh; direct KWin menu address and QtDBus import/rendering/fixture action, no applet. Popup/input remain outstanding. No installed changes.

Menu gate 89c5a2e: all earlier regressions pass, native menu export false, KWin address empty. Correct missing registrar discovery name in private Wayland gate only. Retry bash qualify-standalone-menu.sh. No full X11 registrar or installed changes.

Direct menu gate passed at 843af6e, including old rename defect and native callback. Next bash qualify-standalone-tray.sh; primary-output tray watcher and pixmap candidate only. No installed changes.

Tray gate 12e7ebf failed before pixmap rendering: same-process multiple D-Bus connections rejected by old guard, QML SCRIPTABLE false model. Corrective patch pending host qualification. Retry bash qualify-standalone-tray.sh. No installation.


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
