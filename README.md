# UnityQt (UnityPlasma)

Experimental standalone Qt 6 desktop shell for KWin Wayland on Kubuntu, developed in the private UnityPlasma repository. It uses native KDE services and application styling, not Plasma panels, applets, a running plasmashell, or a new compositor. Historical Unity 7 is the visual reference; exact fidelity is not yet qualified.

## Current checkpoint — 16 December 2026

Source baseline integrated into `main`; development history retained on `development/panel-baseline`. Latest operator-accepted runtime: `8eb85817fdab13770bc5dadccb320a5f47f2ffbf` (panel typography; operator report). The documentation merge does not install or restart anything.

Working on the operator's single-monitor laptop:
- Standalone direct same-account login; guarded shell-only updates and controlled rollback evidence.
- Launcher tasks, pins, drag reorder, Trash, virtual desktops and touchpad gestures.
- Active-window global menu, native indicators, Dash application and file search, native Super activation.
- Native wallpaper picker, persistent wallpaper and adaptive launcher/Dash tint.
- Native Alt HUD for currently exported menu actions; actual About dialog confirmed. Dash and HUD dismiss on virtual desktop changes.
- Launcher running markers and counts limited to the current virtual desktop, including touchpad switches; pins unchanged. Physically qualified on a single monitor ([details](docs/launcher-desktop-isolation.md)); multi-monitor and mixed DPI are outstanding.
- Maximized-window drag-to-restore from the top panel: no pointer jump, native KWin restore and Escape, session-exclusive KWin plugin. Physically qualified on a single monitor ([details](docs/panel-window-drag.md)); multi-monitor and mixed DPI are outstanding.

**Panel appearance:** shared 22 DIP icons and [11 pt clock, title and global menu typography](docs/clock-typography.md) integrated into main; physically accepted by operator report. Native font family retained.

Remaining: visual refinements, external/mixed-DPI displays and hotplug, clean logout / stock Plasma return, longer performance tests, and release packaging/qualification. This is an experimental development baseline, not a production release.

**Functional desktop:** [desktop UX refinement](docs/desktop-ux.md#final-physical-acceptance-and-integration) integrated into main; cloud/host 315/315 each, guarded update PASS, physical functionality and appearance accepted, including repeated duplication and inline rename. The raw automated copy observation remains inconclusive; checker corrected without runtime changes.

## Existing development installation

In the already selected UnityQt session, from a clean checkout on the intended branch:

```bash
cd ~/Projects/UnityPlasma/source
git pull --ff-only
bash update-standalone.sh
```

The guarded updater stages, checks, and replaces only the owned running UnityQt shell; it verifies KWin and existing windows and retains rollback. Close shell-owned file dialogs first. Do not run it from stock Plasma. Documentation-only updates need no runtime installation.

Read-only current-session inspection: `bash /usr/local/share/unityqt-standalone/session-check.sh`. Evidence ZIPs are created in the user's home directory. Fresh installation is not a general end-user workflow: the registrar is pinned to a specifically qualified historical manifest; see [installation limits](docs/experimental-install.md).

## Documentation

- [Current qualification and evidence](docs/status.md)
- [Next work](docs/roadmap.md)
- [Handoff](docs/handoff.md)
- [Development workflow](docs/development.md) and [AGENTS.md](AGENTS.md)
- [Standalone architecture](docs/standalone-architecture.md)
- [Session scope](docs/session-scope.md) and [same-account workflow](docs/same-account-session.md)
- [Appearance policy](docs/appearance-policy.md)
- [Evidence index](docs/evidence-index.md)
- [Launcher virtual-desktop isolation](docs/launcher-desktop-isolation.md)
- [Launcher workspace scroll navigation](docs/launcher-workspace-scroll.md) (candidate)
- [Launcher Trash state and quicklist](docs/launcher-trash.md) (candidate)

[Previous version and historical notes](https://github.com/NeilRuffell/UnityPlasma/blob/f3404f6857062049a45a75049e853ee23e215d40/README.md).
