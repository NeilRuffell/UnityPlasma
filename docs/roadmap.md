# Continuation handoff

Repository: https://github.com/NeilRuffell/UnityPlasma (private).
Candidate: development/panel-baseline; resolve latest HEAD before modifying. Last implementation commit c56f614495b9876c5ebb373def7887cc6597c72f introduced preview. Latest automated host qualification ba6511c0f2e6e0475a4a7965d7c369bac608aded passed two outputs. Main remains untouched. Documentation checkpoint changes no runtime code.

## Start here

Read ../AGENTS.md, ../README.md, status.md, roadmap.md, development.md and evidence-index.md via GitHub connector, then inspect files pertinent to next patch. Other repositories (AmbianceQt, AirClassic, chromium-classic-ui, ubuntu-unity-setup, plasma-gnome2-menubar) may be consulted read-only for relevant techniques, never modified without separate request. No reliance on prior chat availability.

Operator is developing a near-1:1 Unity 7 shell for Plasma 6 / KWin Wayland on Kubuntu 26.10, not a compositor fork. Historical target selected during development is Ubuntu 16.04 Unity 7.4.5+16.04.20190312-0ubuntu1. Core functional baseline exists. Preview startup screenshot and geometry passed at d1ef465; physical interaction acceptance remains unconfirmed. See preview-results.md. Historical appearance inventory passed at af6bf03; wallpaper candidate passed at 381c769. Pinned historical font resolution failed at d68b0f3. Operator directs native icon themes, customizable wallpaper and installed-only Ubuntu font defaults. Native font defaults passed at fb5ee6d. Operator approved experimental session and multi-monitor work before indicators. First shell audit succeeded at e060b96; full gate failed on absent debug marker. Retry bash qualify-login-shell.sh; see login-shell-first-results.md and session-scope.md. HUD last.

## Operator workflow

- Work directly in GitHub on candidate branch, verify exact latest ref and use expected SHA when updating; no main merge/host install without explicit permission.
- Read relevant repository docs and exact release source before changes. Use pinned original assets and independent matched captures; never guess accuracy percentages. Separate software fixture, nested, physical and historical evidence.
- Provide one short command to build/test in existing checkout and one evidence ZIP. Review ZIP integrity, exact source revision, statuses, logs and images. Continue directly to next coherent patch on archive submission, no redundant permission step. Report concise technical changes, outstanding limitations and Required from you.
- Keep all qualification and preview sessions disposable: fresh XDG paths, private D-Bus, stage only, intercept every session/power action. Not a VM sandbox. Never exercise actual host power/session controls as a test.
- Be concise, factual, direct; HK-47-inspired technical wording. Explicitly distinguish untested behavior and decisions. No background-work promises.

## Initial command

```bash
cd ~/Projects/UnityPlasma/source && \
git pull --ff-only && \
bash preview.sh
```

Ask for a whole-desktop screenshot if no preview evidence is available, and proceed with source inventory where possible. Preview starts disposable native menu fixture. Do not claim preview passed from the operator's brief acknowledgement.

## Copy-paste new-chat prompt

Continue development of my private GitHub repository NeilRuffell/UnityPlasma on development/panel-baseline. Use the GitHub connector and read AGENTS.md, README.md, docs/handoff.md, docs/status.md, docs/roadmap.md, docs/development.md and docs/evidence-index.md first. Verify current branch HEAD. Do not start over. The core shell baseline and two same-scale nested outputs passed; preview is available, but historical fidelity and remaining interaction/production work are outstanding. Begin with the next concrete task in the roadmap, using my preview evidence if I supply it. Keep Plasma/KWin Wayland intact, target original Ubuntu 16.04 Unity 7, and implement HUD last. Work directly on the candidate branch, use independent evidence and exact release sources, and provide a single terminal command per iteration. When I upload a ZIP, inspect its logs and images, record results, then commit the next patch without asking for another approval. Do not merge main or install into my regular session without my explicit approval. Keep nested power actions intercepted. Be concise and factual. Report remaining work, known defects, test limitations and Required from you.

Current milestone: ed99acd7 independent shell gate passed. Dedicated-account installation explicitly rejected; no host installation. Read same-account-session.md, run bash qualify-reload.sh, implement direct login using existing user and live shell-only update with rollback; preserve AirClassic override and regular Plasma settings. Do not claim physical login or app continuity until measured.

Reload passed at 11262ad; next bash qualify-config-namespace.sh. Existing legacy entry observed in host preflight. See same-account-session.md; do not install until config isolation and routing qualified.

First namespace gate failed at 3bbd093; recover disposable files with python3 tools/recover-config-namespace.py config-namespace-EkaTwJ4T. No rerun needed. Supervisor now reports child failures instead of waiting for timeout. See same-account-session.md.

Recovered config diagnostic: stock floating=0 additions match native KDE migration source; separate Unity config contains correct panel values. Retry bash qualify-config-namespace.sh with explicit migrated stock floating=1. Exact byte comparisons retained. See same-account-session.md; no installer yet.

55a767a first-exit migrated-profile isolation and reload passed; second shell final shutdown crashed 139, final config gate not reached. Next recover with python3 tools/recover-config-namespace.py config-namespace-WSZ2sUdc. See same-account-session.md. No installation yet.

Recovered 23a3qiq_ diagnostics: both configs byte-identical after crash; fault in Mesa Gallium worker thread during termination. Root cause unknown. Next bash qualify-config-namespace.sh with graphics diagnostics, normal render loop; optional --basic-render-loop for comparison only. No installer yet.

Full namespace/reload gate passed at f76bba3 with default GPU/threaded rendering; earlier crash not reproduced. Same-account experimental registration candidate: bash install-session.sh, native login using existing account, run installed session-check.sh. Live update transaction next, not yet implemented. See same-account-session.md. Preserve AirClassic and stock settings.

First physical login/layout and stock config hash check pass at 4b0c1ff; operator questions dependence on Plasma panels/widgets. Read physical-login-results.md before changing runtime. Current alternative plasmashell is not standalone. Preserve checkpoint; investigate independent Qt surfaces/native KDE services and clarify plasmashell boundary. No live restart or logout; live updates still pending.

Operator explicitly confirmed standalone UnityQt shell (no plasmashell, containments, stock applets). Read standalone-architecture.md first. First gate bash qualify-standalone.sh. Current physical login is legacy checkpoint; do not install or restart it for this test. Reuse rendering QML and assets; migrate hosting and service integration. Direct existing-account login and app-preserving updates remain required.

First standalone gate at 05ae444 compiled, ldd no Plasma libs, runtime readiness failed. Retry bash qualify-standalone.sh with corrected compositor scale and per-surface diagnostics. No installed changes; preserve current legacy login. See standalone-architecture.md.

Standalone edge surfaces passed at 5e8c568; next bash qualify-standalone-reload.sh, actual maximized fixture persists across shell-free gap. No installed changes. See standalone-architecture.md.
## Next concrete task
Session menu and restored window artwork FULL PASS at ef8f99c: all statuses zero, 12 SVG hashes matched, visible controls and minimize guard, native Oxygen QMenu and five intercepted actions, disabled/invalid rejection. Next bash qualify-standalone-release.sh builds a separate release executable from the shared surface/backend code without fake-input or test command processing, starts it in the same private virtual compositor after the probe exits, asserts app/KWin and geometry retained, no Plasma linkage or input authorization, graceful shutdown. Real session routes use KDE authorization, ScreenSaver, LogoutPrompt and logind; actual system actions disabled in isolated smoke. Direct login registration, native service lifecycle, physical testing and rollback still pending. No install or logout.

Next staged direct selectable Wayland login supervisor, native service lifecycle, reversible registration and shell-only update/rollback. Physical/hotplug, historical reference, resource measurements; HUD last.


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
