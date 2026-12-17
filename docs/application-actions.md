# Plasma application actions in launcher quicklists — candidate, 17 December 2026

Branch `claude/project-thread-er2exi` from main `f8eabff`. Shell-only change: deployed with `update-standalone.sh`, **no login maintenance and no re-login**. Not merged.

Unity quicklists already showed static desktop actions (`KService::actions()`) and Unity LauncherEntry dynamic quicklists. Plasma's task manager offers more for the same application, independently of what the desktop file declares. This candidate adds those generic capabilities and keeps Unity's quicklist rendering. It does not import Plasma's window-management menu entries (virtual desktops, activities, More…) or its styling.

## What Plasma does (plasma-workspace / plasma-desktop 6.7.5)

Traced from the v6.7.5 tags, which match the qualified KWin 6.7.5:

| Capability | Plasma predicate | Plasma activation |
|---|---|---|
| Open New Window | `libtaskmanager/tasktools.cpp` `canLauchNewInstance`: a resolved service; not `NoDisplay`; not `SingleMainWindow`; not `X-GNOME-SingleWindow`; and no desktop action whose **identifier** starts with "new" and ends with "window" (case-insensitive) or equals `WindowNew`. Window tasks only: `LauncherTasksModel` returns false. | `WaylandTasksModel::requestNewInstance` → `runApp` → `KIO::ApplicationLauncherJob(service)` |
| Places | `applets/taskmanager/backend.cpp` `placesActions`: `Categories` contains `FileManager`. Rows from `KFilePlacesModel`, hidden places skipped, later groups as submenus, more than 7 top-level entries cut to 5 plus "N more Places…". | `ApplicationLauncherJob(service)` with the place URL |
| Recent files | `recentDocumentActions`, used only when there are no places: `PlasmaActivities::Stats` `UsedResources \| RecentlyUsedFirst \| Agent(desktop file name) \| Type::any() \| Activity::current()`, at most 5; nothing when `kactivitymanagerd-pluginsrc` `what-to-remember` = 2. Heading becomes Downloads, Connections or Places when every item is one; "Forget Recent …" after a separator. | `handleRecentDocumentAction`: the application if it handles the MIME type, otherwise `KApplicationTrader::preferredService`; `ApplicationLauncherJob` with the URL. Forget: `KAStats::forgetResources` |
| Media controls | `ContextMenu.qml`: `Mpris2Model::playerForLauncherUrl(url, pid)` (instance PID, KDE PID, then MPRIS `DesktopEntry`), `canControl`, and not more than one window. Previous / Play-Pause / Next / Stop with `can*` enabling. Restore for a launcher item without new-instance when `canRaise`; Quit when there is no window and `canQuit`. | The player's own MPRIS methods |
| Mute | `Task.qml` `updateAudioStreams` over `PulseAudio.qml`: non-virtual sink inputs matched by portal app id, then PID (or a child in the same cgroup), then, for applications never matched by PID, `application.name`. Window tasks only. | Mute all streams, or unmute all if all are muted |

Plasma's `jumpListActions` also contains a `systemsettings.desktop` special case. It is application-specific and is **not** imported.

## Implementation

- `standalone/application-actions.{h,cpp}`
  - `canLaunchNewInstance`: a port of `canLauchNewInstance`, which libtaskmanager does not export. Linking libtaskmanager is also excluded by the existing linkage gate.
  - `places`: uses `KFilePlacesModel` (KIOFileWidgets, already linked).
  - `recentDocuments`, `serviceForRecent` and `forgetRecentDocuments`: use `PlasmaActivities::Stats` and `KApplicationTrader`.
  - `audioStreams`: Plasma's matching rules over KF6PulseAudioQt. plasma-pa's QML module is not used because its plugin links libplasma.
  - `parentPid`: KSysGuard's same-cgroup rule, read from `/proc`.
- `standalone/LauncherMediaPlayers.qml` loads Plasma's own `Mpris2Model` (QML module `org.kde.plasma.private.mpris`, libkmpris, no libplasma) through a `Loader` in `StandaloneLauncher.qml`. A missing module leaves only the media rows absent and logs `UNITYQT_APPLICATION_SERVICE_UNAVAILABLE media`.
- `LauncherPopupHost::collectApplicationActions` takes a snapshot when a quicklist opens, as Plasma builds its menu. It logs `UNITYQT_APPLICATION_ACTIONS {desktopId, capabilities, mediaModel, audioModel}`. Player state and mute state are watched through their notify signals while the quicklist is open; there is no timer.
- Activation goes through `ApplicationCatalog`: `launch` for a new instance, and the new `launchService` for places and recent files. Both use `KIO::ApplicationLauncherJob` behind the existing launch gate. The log markers are `UNITYQT_APPLICATION_ACTION_ACTIVATE`, `UNITYQT_APPLICATION_LAUNCH` and `UNITYQT_APPLICATION_OPEN_URLS`.
- Window PIDs are now passed from `LauncherSurface.qml` to the host.
- Build: `PlasmaActivitiesStats` and `KF6PulseAudioQt` are optional `find_package` dependencies. Without them, the recent-files or Mute rows are absent, and the physical checker fails the capability check. Linkage gates now block `libPlasma`, `libPlasmaQuick`, `libKF6Plasma*` and `libtaskmanager` precisely, so `libPlasmaActivitiesStats` is allowed.

### Quicklist order

GetMenus order, with the Plasma groups inserted before the bold application row:
1. Exporter rows, desktop actions, then **Open New Window**.
2. **Places** or **Recent Files**, with a heading.
3. **Media controls** and **Mute**.
4. The bold application name, then window rows (two or more windows), then Lock/Unlock and Quit.

Separators are placed only between non-empty groups.

### Redundancy

- Open New Window is suppressed by Plasma's action-identifier rule. Labels are never compared, so a localized or unusual label is irrelevant: the fixture with `Actions=compose` labelled "New Window" still gets the generic row, and `NewWindow` labelled "Fixture Fenster" does not.
- Open New Window is never offered for an application that is not running. The Unity icon itself launches it.
- There is at most one Quit: an exporter quit item replaces the shell Quit (as before), and the player's MPRIS Quit appears only when the application has no window.
- Restore appears only for a windowless player, as in Plasma.

### Deviations and limits

- Unity quicklists have no section headings or submenus.
  - A heading is a disabled row.
  - A later places group is shown inline after a separator, but still counts as one entry for Plasma's 7/5 truncation. "N more Places…" reopens the quicklist with every place. The fixture's default places (5 entries) do not reach the truncation threshold, so this path is not exercised by any test.
- Labels are English, like the existing Unity rows. Plasma's own translations are not loaded.
- Plasma calls `ResourceInstance::notifyAccessed("applications:…")` after `runApp`. The shell's launches do not, so Kickoff's usage ranking is not fed by launcher launches; this is unchanged from before.
- PulseAudioQt connects once when the launcher starts. Without a running sound server, PulseAudioQt's own reconnection applies.
- The audio PID-match cache is per shell process, like Plasma's per-applet cache.

## Activity-manager limbo — correction, 17 December 2026

### Physical finding

On the host, Recent Files was empty for Kate and Ark, although both had `ResourceScoreCache` and `ResourceEvent` records under activity `a41b6535-…`, with correct agents, both libraries linked and history enabled. `org.kde.ActivityManager.Activities.CurrentActivity` returned an empty string, so `Activity::current()` matched nothing.

### Root cause (kactivitymanagerd 6.7.5, reproduced in the cloud)

- `Activities::Private::loadLastActivity` restores the saved last-used activity from `~/.local/state/kactivitymanagerdstaterc` `[main] currentActivity`.
- `setCurrentActivity` returns false for an identifier that is not in the activity list (`kactivitymanagerdrc [activities]`). The daemon then stays in its "limbo" state: `CurrentActivity` is empty, and there is no fallback.
- In limbo, the statistics plugin also stops recording: `StatsPlugin::addEvents` returns early when `currentActivity().isEmpty()`.
- Only a client calling `SetCurrentActivity` leaves limbo.
- The daemon chooses an activity itself only when no saved id exists (the first of its list) or on first start (it creates and selects "Default").

Reproduced with the sysroot daemon on a private bus:
- one listed activity and no saved id: current is that activity;
- one listed activity and a saved id that is not listed: current is `""`.

A UnityQt session has no plasmashell, so nothing in it acts as the session's activity client. Stock plasmashell does not leave limbo either: it only starts the daemon. Before this correction the shell neither started nor checked the daemon.

Why the saved id on this host stopped matching the activity list is not recorded. It could be an earlier deletion or a restored config file. The targeted run records the activity list, the saved id and the daemon's answers in `activity-state.json`, so the state is captured from now on.

### Correction: `standalone/activity-session.{h,cpp}`

The live shell now has an `ActivitySession`, built on QtDBus only:
- At startup it calls `CurrentActivity`, which D-Bus-activates the daemon the way plasmashell's `KActivities::Controller` does.
- If the answer is empty and the daemon has activities, it calls the public `SetCurrentActivity` with the first identifier of the daemon's own `ListActivities`. That is the name-sorted order used by Next and Previous Activity. The daemon then writes its saved state itself, so the repair persists.
- A valid current activity is never changed.
- With no activities it only waits, because the daemon's first start creates and selects its default activity.
- It never creates, removes or renames activities, and never touches the statistics database.
- It re-checks when the daemon re-registers on the bus or emits an empty `CurrentActivityChanged`. It has no timers.
- Log markers: `UNITYQT_ACTIVITY_CURRENT`, `UNITYQT_ACTIVITY_INITIALIZED`, `UNITYQT_ACTIVITY_LIMBO` and `UNITYQT_ACTIVITY_UNAVAILABLE`.

Privacy and isolation are unchanged:
- the `Activity::current()` filter stays;
- history recorded in another activity is shown only when that activity is current;
- `what-to-remember` is still honoured;
- no identifier is hard-coded.

If the host's list contains several activities and `a41b…` is not the first by name, its older history stays in that activity until the user switches to it, exactly as in Plasma.

### Why the first fixture missed it

Each run started kactivitymanagerd with fresh XDG paths. That takes the daemon's first-start path, which creates and selects a default activity, so a current activity always existed. No test seeded an existing activity list with a non-matching saved id, and no test asserted the daemon's current activity, so the precondition was assumed rather than checked.

The fixture now seeds that state per scale with generated identifiers. It requires, in order:
1. `CurrentActivity` is empty (`activity-limbo-reproduced`).
2. A resource accessed in limbo is neither recorded nor shown (`activity-limbo-hides-recent-files`).
3. `ActivitySession` selects the listed activity and the daemon reports it.
4. The saved state is repaired.
5. A second session leaves a valid current activity alone.
6. The recent-files checks run as before.

## Recent Files absent with a valid activity — root cause and correction, 17 December 2026

### Physical finding

With revision c2ec4e5 installed, `CurrentActivity` returned the listed activity, and it matched the activity of the editor's and archiver's records in the activity database. Recent Files was still absent.

### What was checked and ruled out (plasma-activities-stats and kactivitymanagerd 6.7.5 sources)

- **Agent resolution.** The query's agent is the desktop file name without `.desktop`, as in `Backend::recentDocumentActions`. The daemon stores the client's agent unchanged in `initiatingAgent`. The records matched, so this is not the cause.
- **URL conversion.** `ResultSet::Result::url()` turns absolute paths into `file://` URLs and parses everything else as a URL. Both forms convert correctly, so this is not the cause.
- **Quicklist population.** Recents are read when the launcher item resolves to a service and has no Places group. Editors and archivers are not file managers, so this was not the cause either.
- **ResultSet query (the cause).** `Activity::current()` is turned into a literal activity id by `ActivitiesSync::currentActivity()` when the query runs:
  - That function reads a shared `ActivitiesCache`. The cache lives only while some `KActivities::Consumer` exists; the ResultSet creates a temporary one and drops it again.
  - A new cache starts with the offline default, the null activity `00000000-0000-0000-0000-000000000000`, and loads the real current activity asynchronously.
  - While the cache is loading, the function makes a blocking `CurrentActivity` D-Bus call only when no event loop is running (`QThread::loopLevel() == 0`).
  - In the shell, every quicklist opens from the running event loop. Nothing else kept a Consumer alive, so every query asked for `activity = '00000000-…'` and matched nothing.
  - Plasma never hits this because plasmashell always holds Consumers, so the cache stays loaded.

### Reproduction with existing history

`existingHistory()` in the fixture reproduces the shell's situation:
1. A separate client process records a resource through the activity manager and exits. This is how an editor records history.
2. The test process never recorded that resource. It reads it outside an event loop: found.
3. It reads it again from inside a running `QEventLoop`, which is where the shell opens quicklists: **no rows**.
4. The quicklist opened from the event loop shows no Recent Files either.

Before the correction, steps 3 and 4 failed at all five scales and everything else passed. After it, all five checks pass.

### Correction

- `ApplicationActions::activityTracker()` holds one persistent `KActivities::Consumer`. The launcher popup host creates it at start-up, as plasmashell keeps one.
- The query is unchanged: `UsedResources|RecentlyUsedFirst|Agent|Type::any()`, filtered by the loaded current activity (`loadedCurrentActivity()`).
- The activity filter stays. In limbo the current activity is empty, and the null activity counts as not loaded; in both cases there are no rows.
- An open quicklist reloads its recent documents when the activity manager's `CurrentActivityChanged` or service-status signal arrives. There is no polling.
- `UNITYQT_APPLICATION_ACTIONS` now carries `activityLoaded`.
- The build links `PlasmaActivities` (`libPlasmaActivities.so.7`), which `libplasmaactivities-dev` already provides; no new package is needed.

### Why the fixture missed it

Every fixture check ran from `main()` before `exec()`, where loopLevel is 0. The library therefore took its blocking D-Bus fallback, and the event-loop path the shell uses was never exercised. The new checks run the query and the quicklist from inside an event loop, against history recorded by another process.

## Results (cloud, 17 December 2026)

Evidence levels are stated per line; none of this is physical evidence.

- **Offscreen fixture** `tools/cloud-verify/run-application-actions-test.sh` (`tests/application-actions-test.cpp`, generic fixtures in `tests/fixtures/application-actions/`): 78/78 at each of QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2, including the 7 activity checks and the 5 existing-history checks (76/78 before the tracker correction: both event-loop checks failed). The first candidate had 66/66.
  - Private bus, the real kactivitymanagerd, a private PulseAudio server with a pacat stream, and the real libkmpris QML module with a generic MPRIS player on the bus.
  - Every capability is tested present and absent.
  - Every row is activated and its effect observed: KIO launch marker files (new instance, place URL, recent file path), the activity database emptied by Forget, MPRIS method calls received by the player, and the sink-input Mute state read back with `pactl`.
  - The static check `no-application-specific-rules` passes.
- **Regressions:**
  - `run-launcher-popups-test.sh`: 88/88 at all five scales. The real launcher QML now loads the real Mpris2Model (`mediaModel:true`).
  - `run-launcher-desktop-test.sh`: PASS at five scales, 5/5 mutations detected.
  - `run-launcher-reorder-test.sh`: PASS at five scales.
- **Release shell** (`build-shell.sh`): compiles and links. It needs `libPlasmaActivitiesStats.so.1`, `libPlasmaActivities.so.7` and `libKF6PulseAudioQt.so.5`, and no libPlasma or libtaskmanager.
- **Not run:**
  - Nested KWin. Popup placement code is unchanged, and the new rows are quicklist content.
  - The CMake build on the host (run by the qualification script).
- Cloud sysroot note: the extracted Kubuntu packages lack Qt's `mkspecs/linux-g++/qplatformdefs.h`, so it was fetched from qtbase v6.11.2 for the cloud compile only. `update-mime-database` is run on the extracted sysroot because KSycoca's MIME offers need its output.

## Physical qualification

### Targeted re-run after the Recent Files correction

The same command as below. The `--recent` run now also writes `activity-history.json`, read-only from the activity manager's database: resource counts per recording application in the current activity, and no file names. The checker requires every quicklist of an application with such history (and no Places group) to list Recent Files with the tracker loaded (`history-shown-as-recent-files`, `history-activity-tracker-loaded`).

### Targeted re-run after the activity correction

Already-installed packages need nothing more. From the UnityQt session (shell-only, no logout):

```bash
cd ~/Projects/UnityPlasma/source && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-application-actions.sh --recent
```

The `--recent` run:
- records `activity-state.json`;
- reruns the automated host fixture, which now includes the seeded limbo;
- asks for only one live step: open a file in an application that records history, then use its Recent Files row.

Steps already accepted are reported as SKIP ("not in targeted run").

### Full procedure

**Prerequisite (once, before updating):** the two optional development packages.

```bash
sudo apt install libplasmaactivitiesstats-dev libplasmaactivities-dev libkf6pulseaudioqt-dev
```

Then, from the UnityQt session (shell-only, no logout):

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin claude/project-thread-er2exi && git checkout claude/project-thread-er2exi && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-application-actions.sh
```

The script:
- records the runtime's capabilities;
- builds and runs the host offscreen fixture at five scales. Audio is skipped there if the `pulseaudio` daemon is not installed;
- guides eight steps with the operator's own applications, waiting for the shell's journal markers;
- asks eight questions;
- writes `~/unityplasma-standalone-application-actions-XXXXXXXX.zip`, checked by `tools/check-application-actions.py --physical`.

The checker requires, for each step, a successful activation marker and a "yes" from the operator; a skipped step is reported as SKIP. It also checks every quicklist shown during the session for:
- a single Quit;
- no duplicate new-window row;
- no window-only rows for launcher items;
- no media rows with two or more windows.

It takes no KWin snapshots.

## Physical acceptance — 16 December 2026 local

Physical qualification at `d30fd041b8c2164832596ca2860f6fd963773dfa` (16 December 2026 local): `unityplasma-standalone-application-actions-zOoqR68L.zip` reports PASS 0 (8 skipped), five host fixture scales passing, valid current activity and saved state, loaded tracker, Kate Recent Files displayed and two activation markers; operator confirmed successful opening. Earlier physical logs confirmed Dolphin new-window and Places activation and Chrome desktop actions. Media and Mute were not physically qualified; host fixture audio skipped (no private sound server), while cloud audio fixture passed as reported. Ark Recent Files was not individually retested. Operator authorized merge.
