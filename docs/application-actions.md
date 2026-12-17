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

## Results (cloud, 17 December 2026)

Evidence levels are stated per line; none of this is physical evidence.

- **Offscreen fixture** `tools/cloud-verify/run-application-actions-test.sh` (`tests/application-actions-test.cpp`, generic fixtures in `tests/fixtures/application-actions/`): 66/66 at each of QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2.
  - Private bus, the real kactivitymanagerd, a private PulseAudio server with a pacat stream, and the real libkmpris QML module with a generic MPRIS player on the bus.
  - Every capability is tested present and absent.
  - Every row is activated and its effect observed: KIO launch marker files (new instance, place URL, recent file path), the activity database emptied by Forget, MPRIS method calls received by the player, and the sink-input Mute state read back with `pactl`.
  - The static check `no-application-specific-rules` passes.
- **Regressions:**
  - `run-launcher-popups-test.sh`: 88/88 at all five scales. The real launcher QML now loads the real Mpris2Model (`mediaModel:true`).
  - `run-launcher-desktop-test.sh`: PASS at five scales, 5/5 mutations detected.
  - `run-launcher-reorder-test.sh`: PASS at five scales.
- **Release shell** (`build-shell.sh`): compiles and links. It needs `libPlasmaActivitiesStats.so.1` and `libKF6PulseAudioQt.so.5`, and no libPlasma or libtaskmanager.
- **Not run:**
  - Nested KWin. Popup placement code is unchanged, and the new rows are quicklist content.
  - The CMake build on the host (run by the qualification script).
- Cloud sysroot note: the extracted Kubuntu packages lack Qt's `mkspecs/linux-g++/qplatformdefs.h`, so it was fetched from qtbase v6.11.2 for the cloud compile only. `update-mime-database` is run on the extracted sysroot because KSycoca's MIME offers need its output.

## Physical qualification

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
