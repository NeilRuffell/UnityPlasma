# Persistent global menu and application name

Status (17 December 2026): **physically accepted on the single-monitor host; PR #4 accepted for merge.** Shell-only change; `update-standalone.sh` applies it with no logout or re-login. Main's launcher application actions (PR #3) were merged into this branch with no functional overlap.

## Operator direction

This is an intentional departure from Unity 7. Unity 7.4.5 (`panel/PanelMenuView.cpp`) shows the window title and reveals the menus only while the pointer is over the panel. The operator asked for a modernised layout instead:

| Active window | Left of panel | Global menu |
|---|---|---|
| Not maximized | Application name, at the existing title position | Always visible, starting right after the name's rendered width |
| Maximized | Existing window controls in place of the name | Always visible, at the existing maximized position (`4 + 3×19 + 4` = 65 logical px) |
| No exported menu | Name (not maximized) or controls (maximized) | None |
| No active window | "Ubuntu Desktop", as before | None |

No hovering is needed for any of it. The operator mentioned a reference image for layout and positioning, but none was attached to the request, so this follows the written specification.

## Implementation

Files changed: `containments/panel/contents/ui/PanelSurface.qml` and `standalone/StandalonePanel.qml`. It reuses the existing native menu import, `NativeMenu` QMenu popups, menu-label delegates, title text and `WindowControls.qml`. The historical fixtures and the Plasma containment `main.qml` keep `persistentMenus: false`, so their behaviour is unchanged.

- **`persistentMenus`** (PanelSurface, default off). When on:
  - the window controls stay visible whenever the active window is maximized, instead of only on hover;
  - the title stays visible alongside the menus;
  - the menu host's `x` is `ceil(title.x + title.width) + 4`. The gap of 4 is the same as the existing gap between the window controls and the menu host, so the visible gap between the name and the first menu text is 10 logical px in both layouts.
- **Rendered width.** Positioning uses the title `Text` item's laid-out width (`implicitWidth`, multiplied by the existing fixture scale, which is 1 in the native shell). It does not count characters.
- **Constrained widths and long names.** The space between the title start and the indicators is shared:
  - the name keeps its full width when the name and menus fit;
  - otherwise the name gets whatever the menus leave, but never less than a third of that space;
  - an elided name ends with "…" (`Text.ElideRight` on the label and its outline);
  - menus past the indicators are clipped by the existing menu host, exactly as before.
- **Application name** comes from one resolver, `ApplicationIdentity` (`standalone/application-identity.*`), exposed to the panel as `unityApplicationIdentity`. It is a port of **Plasma 6.7.5's own task-manager resolver**, called the same way `WaylandTasksModel` calls it: `appDataFromUrl(windowUrlFromMetadata(appId, pid, resourceName))`, with `resourceName` empty for Wayland clients. The panel shows the resulting `AppData.name`. Source: plasma-workspace `v6.7.5` `libtaskmanager/tasktools.cpp`, matching the installed `kwin-wayland`/`libtaskmanager6` 6.7.5. The port keeps KDE's LGPL SPDX header and attribution.
  - **Port, not link.** `libtaskmanager` is installed, but its headers ship only in `plasma-workspace-dev`, which is not a build dependency, and the library is Plasma's task-model library. So the four functions are ported with identical behaviour:
    - `windowUrlFromMetadata`, in this order:
      1. `StartupWMClass`, ignoring case;
      2. an `app_id` that is a path;
      3. `DesktopEntryName`, ignoring case;
      4. `Name`;
      5. the process;
      6. a unique reverse-DNS `*.<app_id>` entry;

      when several entries match, KDE's menu-ID ordering decides.
    - `servicesFromPid`: Snap `BAMF_DESKTOP_FILE_HINT`, AppImage `APPDIR`, then the command line.
    - `servicesFromCmdLine`: `Exec` matching with and without path and arguments, then the binary as a last resort.
    - The id, name and URL part of `appDataFromUrl`.

    Parity is not assumed: the cloud fixture compares every case against the real `libtaskmanager.so.6.7.5`, and the host check compares every live window against the installed library.
  - **Functions not present in 6.7.5.** `serviceFromMetadata()` and `servicesFromEnvironment()` exist only on plasma-workspace master. They split the same logic differently (desktop entry name before `StartupWMClass`, X11 class too). They are not part of the 6.7.5 platform, so they were not ported.
  - **Removed.** The previous custom cgroup, sandbox-scope and launch-scope rules are gone. Plasma does not use systemd scopes for identity.
  - **Chromium.** The observed `app-org.chromium.Chromium-235835.scope` has a numeric suffix. KIO 6.29's scope names are `app-<desktop name>-<UUID>.scope` (`kio` `v6.29.0` `src/gui/systemd/scopedprocessrunner.cpp`), so this scope was not created by KIO for an installed `org.chromium.Chromium.desktop`. It appears to be a name Chromium chooses for itself, which matches the earlier finding that the resolver found no such entry. A self-chosen scope name is not evidence of an installed entry, and Plasma ignores it. The window now resolves exactly as Plasma resolves it. The host check prints Plasma's own result, the shell's result, the process command line and every installed entry that any rule could relate to the window, so the actual entry is identified from evidence rather than assumed.
  - **Fallbacks.** Plasma's result can be a binary name when no entry matches (`AppData.name` from the URL). Without any result, the `app_id` is shown, and the caption only when there is no `app_id`. Each new window logs one `UNITYQT_APP_IDENTITY app_id pid -> url name=…` journal line. There are no per-application patches, aliases, exceptions or offsets.
- **Unchanged.**
  - Fonts: `nativeTitleFont`, `nativeLabelFont`, the colours, outlines and render type.
  - Menu entry padding and highlight, and the menu popup, keyboard and submenu code.
  - Window control artwork, size and position (x = 4).
  - The per-output panel instances.
- **Panel drag-to-restore** is unchanged in behaviour. Its bounds already excluded the visible controls and menus, so with persistent menus the drag area starts right of the last menu entry.

## Evidence

Resolver fixture `tests/application-identity-test.cpp` exercises the production lookup. That means the real KService/KSycoca on private XDG directories that hold only fixture entries, plus real helper processes for the PID paths. Cloud run on the extracted Kubuntu 26.10 KService and **libtaskmanager 6.7.5** (`tools/cloud-verify/run-application-identity-test.sh`): **RESULT PASS, 43/43** (37 resolver and parity checks, plus 6 helper preconditions). Every case is also resolved by the real `TaskManager::windowUrlFromMetadata` and `appDataFromUrl`, and URL, name and id must be identical. It covers:
- **Native:** an exact desktop ID with a localized `Name[fr]`, and a case-insensitive ID.
- **Mismatched Wayland `app_id`s:** `StartupWMClass` (including case), `Name`, the reverse-DNS suffix, the exact `Exec` command line, and the `Exec` basename.
- **Packaging formats:** a `NoDisplay` entry, Snap (`BAMF_DESKTOP_FILE_HINT`), Flatpak (exported desktop ID in a second data directory), AppImage (`APPDIR`), and a custom user entry overriding a system entry.
- **Fallbacks:** an unknown process (binary name), a Chromium-like self-named scope that is not used, an empty `app_id`, and an ambiguous `StartupWMClass` (Plasma's choice).
- **Entry point:** the panel's `resolve()` and its cache.

**Process-based fixture failures on the host (fourth round, `b28bc03`): fixture-environment defect, production resolver unchanged.**
- **Symptom.** The six failures were exactly the six cases that spawn a helper process: exact command line, command basename, Snap, AppImage, unknown process, and self-named scope.
- **Cause.** The helpers were copies of the system `sleep`. On Ubuntu 26.10 that is the `rust-coreutils` multi-call binary (`coreutils` pre-depends on `coreutils-from-uutils`), which selects the utility from `argv[0]`. Copied under another name it exits at once: running the 26.10 binary as `uqt-exact` prints "coreutils: unknown program 'uqt-exact'" and exits 1. The cloud container's GNU `sleep` hid this.
- **Proof against Plasma.** The cloud fixture was rerun with helpers that exit immediately, as on the host. It produced exactly those six resolver failures, and in every one the real `libtaskmanager` 6.7.5 returned the identical result: the binary name, from the dead process's remaining `/proc/PID/stat`. The resolver matched Plasma; there was no running process to resolve.
- **Fix, fixture only.** A dedicated `identity-process-helper` (built by CMake as a dependency of the test) stays alive under any name. Each spawn now asserts, as a separately reported precondition, that the helper is running with the intended command line. No assertion was weakened and no runtime code changed.

Full shell compile and link in the cloud sysroot (`build-shell.sh`): release and probe executables linked, with no new warnings.

Offscreen fixture `tests/panel-menu-layout-test.cpp` loads the real `StandalonePanel.qml` and `PanelSurface.qml` with mock backends and `unityNativeActions: true`, so nothing is forced for determinism. Cloud run on the extracted Kubuntu 26.10 Qt 6.11.2 runtime (`tools/cloud-verify/run-menu-layout-test.sh`): **RESULT PASS, 28/28 checks at each of DPR 1, 1.25, 1.5, 1.75 and 2.** The 28th check, that the window controls load, runs when the original artwork is staged. It covers:
- the name rather than the caption, and menus visible with and without hover and after the pointer leaves;
- the menu start equal to the rendered title width, and the offset between two applications equal to the difference in rendered width;
- the existing title position;
- focus changes, click dispatch to the native dropdown, and maximize and restore;
- maximized controls at x 4 with menus at 65;
- no exported menu in both states;
- the resolver's name for an `app_id` that differs from the desktop ID, the `app_id` and caption fallbacks, and no active window;
- a long name at a 560 px panel (elided, keeping at least a third of the space, with menus inside the panel) and no elision when wide;
- unchanged title and menu fonts.

Regressions, same runtime and scales: `panel-drag-test` PASS (all checks, including menu and controls exclusion and click regressions) and `panel-icon-test` PASS at 1, 1.5 and 2.

### First physical archive (`unityplasma-standalone-panel-menu-1PzuMkmn.zip`, runtime `d96da19`)

- Guarded live update: PASS.
- Host drag fixture: PASS at all five scales.
- Host layout fixture: PASS at 1, 1.25, 1.5 and 2. At 1.75 it failed only on `menu-offset-equals-rendered-width-difference`. The cause was **an assertion defect, not a runtime layout defect**:
  - the runtime places the title at the DPR-aligned `round(6×1.75)/1.75` = 6.2857 and the menu at `ceil(6.2857 + width) + 4`, giving 29 for "Ed" (17.875) and 360 for the long name (349.656), an offset of 331;
  - the assertion assumed the title starts at exactly 6, giving `ceil(355.656) − ceil(23.875)` = 332;
  - the same run's `menu-starts-at-rendered-title-width` check, which uses the real title position, passed.

  The assertion now uses the title's actual position. No runtime change was made.
- The "Cannot open generated/panel-42.png" and "assets.js unavailable" messages came from the fixture copying bare QML without the generated panel strips and window artwork; the live shell stages both. The host script and cloud runner now stage the fixture with the shell's own `stage-panel.py` and `stage-window-art.py`. Captures therefore show the real background and controls, and the fixture also checks that the controls load.
- No operator answers or screen captures were recorded, because the script stops after a fixture failure.

### Second and third physical rounds

- **Second round.** All eight operator checks passed, as did the layout, drag, live-update and login-stage gates. Chromium was shown as `chromium-browser`.
- **Third round, at `063f669`.** Chromium resolved to none (`tty=0 launch=1`), so the custom scope rules were wrong. They were replaced by the Plasma port above.

Validate with:

```bash
cd ~/Projects/UnityPlasma/source && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-app-name.sh
```

The script does the following:
- runs the resolver fixture and the panel layout fixture at five scales;
- takes two delayed captures, one of Chromium and one of another application;
- for every window the shell resolved, runs `identity-parity-probe` with the shell process's own environment. The probe prints the installed Plasma `libtaskmanager` result (loaded with `dlopen`) next to the shell's, plus the command line, Snap and AppImage hints and all related entries. Any mismatch fails;
- asks three questions.

Not covered in the cloud: KWin, real D-BusMenu exporters, physical pointer and keyboard menu navigation, real application names and fonts, multi-monitor output.

## Physical acceptance (17 December 2026)

By operator report, on runtime `e93c5b1` (the resolver code is unchanged since `7923d6c`):
- panel layout qualification PASS, with all eight operator checks passing in the earlier round;
- application-name qualification PASS, including parity of every live window with the installed Plasma 6.7.5 `libtaskmanager`;
- live update and login stage PASS.

The final result for Chromium Classic came from the user-local desktop entry gaining the missing `StartupWMClass`. That is the same thing Plasma needs, and UnityQt has no application-specific change for it.

To re-run after a later change, from the UnityQt session:

```bash
cd ~/Projects/UnityPlasma/source && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-panel-menu.sh && bash qualify-standalone-app-name.sh
```

To roll back, check out an earlier `main` and run `bash update-standalone.sh`.

Multi-monitor and mixed-DPI checks remain with the deferred monitor work.
