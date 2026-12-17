# UnityQt continuation handoff — 16 December 2026

**Functional desktop integrated into main — single-monitor physical acceptance:** runtime `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9` (`codex/desktop-ux`). Cloud and host fixtures 315/315 each; guarded update PASS. Operator explicitly accepted all desktop functionality, second copy, rename editor and gestures. Raw physical archive exit 1 is retained as an inconclusive automated copy observation, not a demonstrated runtime defect; checker corrected without runtime changes. No repeat physical gate required. See [desktop UX](desktop-ux.md#final-physical-acceptance-and-integration).

Repository: https://github.com/NeilRuffell/UnityPlasma (private). Source baseline merged into main; development/panel-baseline retains the development history. Resolve actual branch head before editing; last broadly qualified runtime `fe76caf55ff7c8eb5a2df3ccf79d1cb5e36f6d00`. The installed shell is main `893ca05ff6d1f78bce0fcae67fa5a42c432d4eea` (persistent global menu, PR #4, and launcher workspace scroll, PR #5; guarded shell-only update PASS, `evidence/standalone-live-update-LeeDlXLL`, operator reports all good). The functional desktop and native interaction were physically accepted at `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9` on 16 December 2026. Launcher virtual-desktop isolation was previously qualified at `34a6d8b`. The panel drag-to-restore session KWin plugin and `start-session` (login maintenance at `5480f3a`) are installed and physically qualified on the single-monitor host. Main was fast-forwarded to include each feature on 16 December 2026; the merges themselves introduced no new runtime build.

## Start here

Read [AGENTS](../AGENTS.md), [README](../README.md), [status](status.md), [roadmap](roadmap.md), and [development](development.md). The current status supersedes older dated results. No prior chat is required.

The user's only computer is the development laptop. Kubuntu 26.10 / KDE services and KWin Wayland remain unmodified; installed versions must be reread when necessary. UnityQt uses standalone Qt layer surfaces, native KDE services, no Plasma panels/widgets/plasmashell, and a selectable direct session on the existing user. Do not create another account, restart KWin, force a theme, or log out to apply routine updates. Use real installed native APIs rather than invented replacements. Preserve native QStyle, icons, user settings, display management and gestures.

## Working implementation

- Active task model and window controls use KWin Wayland protocol. Native global menu uses D-BusMenu with a bounded compatibility refresh. Standard menus and controls follow native Qt style.
- Pin, drag/drop, group spread, Trash and virtual desktop selector work; native touchpad switching remains.
- Dash app/file search, Super using the existing native KDE launcher action; Alt HUD searches enabled/visible exported menu leaves, with an observed real About dialog. Both overlays close automatically on native desktop changes.
- Native indicators, wallpaper picker, persistent wallpaper and conservative adaptive tint.
- XDG desktop icons, native KIO file operations, persistent positions, native multiline rename, duplication/Undo and launcher Trash; single-monitor physical acceptance complete.
- Guarded staging and shell-only update preserve running windows and compositor; controlled rollback passed at its earlier revision. Unrecognized service-group processes still block; exact KIO worker allowance is not physically exercised with a worker present.
- Short shell measurement: 0.30% idle CPU and 0.50% Dash-open per single core, 157702 KiB PSS. No direct Plasma/GPU/whole-session comparison.

## Next work

Done: functional desktop and UX refinement are integrated; no outstanding copy or rename acceptance cycle. Physical multi-output, executable-trust-specific evidence and large transfer/cancellation qualification remain deferred.

00. Done: launcher virtual-desktop isolation is in main and physically qualified for the single-monitor configuration (runtime `34a6d8b`, shell-only update; `unityplasma-standalone-launcher-desktops-1FaXjRNA.zip`). Markers, counts, grouping and spread cover only the current desktop, using KWin's Wayland desktop state. Multi-monitor, mixed-DPI and per-output desktops are outstanding (item 2). See [launcher-desktop-isolation.md](launcher-desktop-isolation.md).
0. Done: maximized-window panel drag-to-restore is in main and physically qualified for the tested single-monitor configuration. See [panel-window-drag.md](panel-window-drag.md#physical-results).
   - A session-exclusive KWin plugin calls KWin's native anchored move. It lives under the owned root and is activated only by a UnityQt login's runtime KWin drop-in plus an environment gate.
   - Changes to the plugin or `start-session` go through `login-maintenance-standalone.sh` and take effect at a controlled re-login. Ordinary shell changes stay on `update-standalone.sh`.
   - After a KWin package upgrade: rebuild, rerun login maintenance, then re-login.
   - Multi-monitor and mixed-DPI qualification are outstanding (item 2).
0b. Candidate, not merged: Unity 7 launcher tooltips and quicklists, with panel indicator/tray hover tooltips removed, on `claude/project-thread-71o2ky`. Physically accepted at `c6f5d3c`. The archive's checker failures were tooling defects, and the tooling is now corrected. Not merged, pending final review. See [launcher-popups.md](launcher-popups.md).
0c. Candidate, not merged: Unity 7 animated launcher icon reordering on `claude/project-thread-j8v93b`. Physically accepted by the operator; follow-up corrections (fixed Unity durations, attributed settled-frame evidence) are on the branch; not merged, pending final review. See [launcher-reorder.md](launcher-reorder.md).
0e. Done, merged into main (PR #4): persistent global menu and application-name panel layout on `claude/project-thread-4p3fva` (PR #4; operator-directed departure from Unity 7 hover reveal). Physically accepted 17 December 2026, including Plasma libtaskmanager parity of the application-name resolver. See [persistent-global-menu.md](persistent-global-menu.md).
0d. Accepted for merge: generic Plasma application actions (Open New Window, Places, Recent Files, media controls, Mute) in launcher quicklists on `claude/project-thread-er2exi`. Physical run found activity-manager limbo (empty current activity); corrected with a shell activity client. A second run showed that Recent Files was still absent: queries from the event loop ran without a loaded activity cache. That is corrected with a persistent activity tracker. Fixture 78/78 at five scales; targeted `--recent` physical run PASS 0 (8 skipped), Kate confirmed; media and Mute physical checks outstanding. See [application-actions.md](application-actions.md).
0f. Done, merged into main (PR #5): wheel navigation of virtual desktops over the launcher Workspaces icon, on `claude/launcher-workspace-scroll`. Operator-requested enhancement, not Unity 7 parity. Fixture and nested KWin pass; physically accepted at `0ebb9d0` (single monitor). See [launcher-workspace-scroll.md](launcher-workspace-scroll.md).
0g. Done, merged into main (PR #6), physically accepted at `1324d02`: launcher Trash state (KIO `trash:/` lister, theme `user-trash`/`user-trash-full`) and Unity 7.4.5 "Empty Trash…" quicklist through `KIO::DeleteOrTrashJob`, on `claude/launcher-trash-state`. Host automated qualification PASS; installed shell is `1324d02`. See [launcher-trash.md](launcher-trash.md).
1. Operator-directed visual refinement, evidence-backed matched captures. Done: shared 22 DIP top-panel icon size, physically accepted and in main ([panel-icon-size.md](panel-icon-size.md)). Done: panel typography (clock, title, global menu), physically accepted by operator report and integrated into main ([clock-typography.md](clock-typography.md)).
2. Physical external/mixed-DPI monitor and hotplug, deferred until hardware available; native Meta+P/gestures preserved.
3. Clean logout and ordinary Plasma fallback, including native Super settings. Ask first; this interrupts the only client.
4. Longer performance checks and fresh-install/release packaging, including modern manifest-pinned registration qualification and failed-update recovery.

No production release or exact historical appearance claim. Do not retest every accepted gate unless touched. Latest integrated smoke had one reported defect, overlay persistence; targeted test fixed and qualified it. Full post-fix smoke not rerun.

## Workflow

Use a coherent candidate branch, expected-head commit/ref update, and confirm remote state. For runtime changes the user runs one command from the already selected UnityQt session:

```bash
cd ~/Projects/UnityPlasma/source && git pull --ff-only && bash update-standalone.sh
```

Append focused qualification only when needed. Inspect the ZIP's revision, CRC, exits, relevant logs and screenshots; avoid extra API calls. Report exact changes, remaining work and relevant limitations. Documentation-only commits need no runtime restart. Do not merge or install future changes without explicit approval.

[Previous version and historical notes](https://github.com/NeilRuffell/UnityPlasma/blob/f3404f6857062049a45a75049e853ee23e215d40/docs/handoff.md).
