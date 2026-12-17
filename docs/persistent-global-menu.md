# Persistent global menu and application name

Status (17 December 2026): **candidate on `claude/project-thread-4p3fva`, not merged.** Shell-only change; `update-standalone.sh` applies it with no logout or re-login. Cloud offscreen fixture evidence only; **physical validation is outstanding.**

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
- **Application name** comes from one resolver, `ApplicationIdentity` (`standalone/application-identity.*`), exposed to the panel as `unityApplicationIdentity`. It maps a window's Wayland `app_id` and client PID to the window's desktop entry and shows that entry's localized `Name` (KService). It checks, in order:
  1. the desktop ID equal to the `app_id`, the xdg-shell convention;
  2. the desktop ID named by the client's own sandbox scope in `/proc/PID/cgroup`. snapd's `snap.<snap>.<app>-<uuid>.scope` maps to `<snap>_<app>.desktop`, and Flatpak's `app-flatpak-<id>-N.scope` maps to `<id>.desktop`. These scopes are created by snapd and Flatpak for the application itself. Ordinary `app-*.scope` units are deliberately ignored, because they can belong to the launcher or the terminal that started a process;
  3. the single desktop entry whose `StartupWMClass` equals the `app_id`, ignoring case. If two entries match, this step does not guess;
  4. the desktop ID named by the client's systemd XDG application launch scope. The forms are `app-[<launcher>-]<desktop ID>-<random>.scope` and `app-[<launcher>-]<desktop ID>[@<random>].service`, with `-` inside the ID escaped as `\x2d` ([systemd desktop environment integration](https://systemd.io/DESKTOP_ENVIRONMENTS/)). KIO and other XDG launchers create this scope for the desktop entry they start, but every child process inherits it. So it is used only when the window's process is the launch itself, and both of these must hold:
     - it has no controlling terminal (`/proc/PID/stat` `tty_nr` is 0), which rejects programs started from a shell in a terminal's scope;
     - every process in the scope (`/sys/fs/cgroup/<scope>/cgroup.procs`) that started before it is one of its ancestors. This rejects windows that a still-running application spawned later, and still allows a wrapper script or an exec chain.

     A unique `StartupWMClass` wins over the scope. The scope can settle an ambiguous `StartupWMClass`, because it names the entry that was actually launched.

  `NoDisplay` entries still name their application. Without a matching entry the `app_id` is shown, and the caption only when the window publishes no `app_id` and no sandbox scope matches. Each new window identity logs one `UNITYQT_APP_IDENTITY app_id pid -> desktop-id method` journal line. There are no per-application patches, aliases, exceptions or offsets.

  **Chromium root cause, second correction (17 December 2026).** On the host, Chromium is not a snap. Its window has `app_id` `chromium-browser` and runs in `app-org.chromium.Chromium-235835.scope`, a launch scope that KIO created for `org.chromium.Chromium.desktop`. Steps 1–3 could not match, and step 4 did not exist, so the resolver returned none. Step 4 was added to the same resolver.

  **Chromium root cause, first assumption (superseded).** The first candidate matched `app_id` only against the launcher catalog's desktop IDs and `StartupWMClass`. Ubuntu's Chromium is a snap:
  - its desktop entry is `chromium_chromium.desktop` with `StartupWMClass=chromium` ([Launchpad bug 1750243](https://bugs.launchpad.net/ubuntu/+source/chromium-browser/+bug/1750243));
  - its Wayland `app_id` is `chromium-browser`.

  Neither rule matched, so the raw `app_id` was shown. The catalog's `NoDisplay` filter was not the cause, but the resolver no longer depends on that filtered catalog. Chromium now resolves through its snap scope. The host check records the actual entry and cgroup.
- **Unchanged.**
  - Fonts: `nativeTitleFont`, `nativeLabelFont`, the colours, outlines and render type.
  - Menu entry padding and highlight, and the menu popup, keyboard and submenu code.
  - Window control artwork, size and position (x = 4).
  - The per-output panel instances.
- **Panel drag-to-restore** is unchanged in behaviour. Its bounds already excluded the visible controls and menus, so with persistent menus the drag area starts right of the last menu entry.

## Evidence

Resolver fixture `tests/application-identity-test.cpp` runs on the real KService with private XDG directories that hold only fixture desktop entries. Cloud run on the extracted Kubuntu 26.10 KService (`tools/cloud-verify/run-application-identity-test.sh`): **RESULT PASS, 43/43.** It covers:
- the observed `app-org.chromium.Chromium-235835.scope` with `app_id` `chromium-browser` resolving to "Chromium" for the launched process, and rejected from a terminal or as a later child of a running application;
- generic launch scopes: localized, launcher-prefixed, escaped dash, `.service` with and without an instance, an unknown ID, a non-application unit;
- the precedence of the exact ID and a unique `StartupWMClass` over the scope, and the scope settling an ambiguous `StartupWMClass`;
- a terminal-launched tool and a child of a terminal tab, which are not named after the terminal;
- the launched-process rule on synthetic process tables: leader, wrapper parent, a later child of a running app, outside the scope, a sibling started in the same tick;
- Chromium's snap case: `app_id` `chromium-browser` resolves to `chromium_chromium.desktop` "Chromium" through its snap scope;
- Chromium with no scope is not guessed;
- Chromium by desktop ID and by `StartupWMClass`;
- an exact ID with a localized `Name[fr]`, a `.desktop` suffix, and the exact ID winning over a scope;
- a `NoDisplay` entry;
- a unique `StartupWMClass` with different case, and an ambiguous one that is not guessed;
- a Flatpak scope, including an escaped dash;
- snap names containing dashes, and a snap service unit;
- unverified launch scopes rejected;
- an unknown snap, an empty `app_id`, no match, the live `/proc` path and the cache.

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

### Second physical round

All eight operator checks passed, as did the layout, drag, live-update and login-stage gates. One defect was found: Chromium was shown as `chromium-browser`. The resolver above fixes it; this is a runtime change. Validate it with:

```bash
cd ~/Projects/UnityPlasma/source && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-app-name.sh
```

The script does the following:
- runs the resolver fixture and the panel layout fixture at five scales;
- takes two delayed captures, one of Chromium and one of another application;
- records the shell's `UNITYQT_APP_IDENTITY` lines with each window process's cgroup and the matched desktop entry;
- asks three questions.

Not covered in the cloud: KWin, real D-BusMenu exporters, physical pointer and keyboard menu navigation, real application names and fonts, multi-monitor output.

## Physical validation (required)

From the running UnityQt session (no logout):

```bash
cd ~/Projects/UnityPlasma/source && git fetch origin claude/project-thread-4p3fva && git checkout claude/project-thread-4p3fva && git pull --ff-only && bash update-standalone.sh && bash qualify-standalone-panel-menu.sh
```

`qualify-standalone-panel-menu.sh` does the following:
- reruns both fixtures on the host Qt at five scales;
- takes three delayed full-screen captures (restored, maximized, and an application without a menu). Spectacle waits 4 s so the target window is active and KWin's 600 ms popup fade has passed;
- asks eight questions on name, menus, controls, missing menus, focus, menu interaction, fonts and panel drag. Answers such as "yes perfect" count by their first word.

The evidence is `~/unityplasma-standalone-panel-menu-XXXXXXXX.zip`.

Rollback: check out `main` and run `bash update-standalone.sh`.

Multi-monitor and mixed-DPI checks remain with the deferred monitor work.
