# Roadmap and acceptance gates — 16 December 2026

Current runtime `86adfcc7a5b6e98488ed028933e8f700e8a1d6c9`; [status and evidence](status.md). This roadmap supersedes the older sequence. HUD is implemented as the final major feature, and its actual application action and desktop dismissal are physically verified.

| Work | Status | Next acceptance |
|---|---|---|
| Standalone native core | Single-monitor baseline passed | Regression only when affected |
| Guarded live updates | Physical pass; controlled rollback passed at earlier revision | Physically exercise exact KIO-helper exemption and spontaneous failure recovery |
| Native Super / Alt HUD | Keyboard activation and real application action passed | Preserve configurable native routing; stock Plasma return |
| Panel drag-to-restore (maximized window via top panel) | In main; physically qualified (single monitor) | Multi-monitor and mixed-DPI qualification with the monitor work; regression only when affected; see [panel-window-drag.md](panel-window-drag.md) |
| Panel typography (clock, title, global menu) | Integrated into main; clock, title and menu physically accepted by operator report; cloud fixture PASS | Further visual refinements only as directed; see [clock-typography.md](clock-typography.md) |
| Persistent global menu and application name | Physically accepted (single monitor) 17 December 2026; merged into main (PR #4); resolver is a port of Plasma 6.7.5 libtaskmanager with physical parity | Regression only when affected; multi-monitor with the monitor work; see [persistent-global-menu.md](persistent-global-menu.md) |
| Shared top-panel icon size (22 DIP) | In main; physically accepted (single monitor) | Regression only when affected; see [panel-icon-size.md](panel-icon-size.md) |
| Launcher virtual-desktop isolation | In main; physically qualified (single monitor) | Per-output desktops, multi-monitor and mixed DPI with the monitor work; regression only when affected; see [launcher-desktop-isolation.md](launcher-desktop-isolation.md) |
| Launcher tooltips and quicklists (Unity 7) | Physically accepted at `c6f5d3c` (single monitor, scale 1.5); not merged pending final review | Merge on approval, then matched reference captures; multi-monitor with the monitor work; see [launcher-popups.md](launcher-popups.md) |
| Launcher workspace scroll navigation (enhancement, not parity) | Merged into main (PR #5); host fixture PASS at 5 DPRs, nested KWin 28/28; physically accepted at `0ebb9d0` (single monitor) | Regression only when affected; per-output desktops with the monitor work; see [launcher-workspace-scroll.md](launcher-workspace-scroll.md) |
| Launcher icon reordering (Unity 7 animated drag) | Physically accepted on `claude/project-thread-j8v93b` (PR #2); fixed Unity durations; not merged | Final review and merge on approval; multi-monitor with the monitor work; see [launcher-reorder.md](launcher-reorder.md) |
| Plasma application actions in quicklists | Accepted for merge; cloud fixture 78/78 at five scales; physical Recent Files PASS 0 (8 skipped) | Media and Mute physical verification outstanding; see [application-actions.md](application-actions.md) |
| Desktop icons and native interaction | Integrated; single-monitor physical acceptance complete, including second copy and inline editor; cloud/host 315/315 | Physical multi-output, explicit executable-trust and large-transfer/cancellation checks deferred; regression only when affected; [details](desktop-ux.md#final-physical-acceptance-and-integration) |
| Launcher Trash state and Empty Trash quicklist (Unity 7.4.5 on KIO) | Merged into main (PR #6); physically accepted (single monitor) at `1324d02`; host KIO backend and 5-DPR fixtures PASS | Regression only when affected; multi-monitor with the monitor work; see [launcher-trash.md](launcher-trash.md) |
| Visual refinement | Open | Operator-selected issues, matched geometry/font/DPR captures; no generic style overrides |
| Physical multi-monitor | Deferred | Panel drag-to-restore across outputs and mixed DPI; launcher desktop isolation with per-output virtual desktops; external attach/detach, rearrangement, mixed DPI, reserved areas, task mapping, launcher/indicator policy, native display/gesture controls |
| Login/logout & normal Plasma | Open | Explicit operator-approved session transition, route cleanup, stock config and launcher shortcut preservation |
| Performance | Short sample only | Longer idle/interactive, real compositor process, GPU and comparable stock Plasma baseline |
| Release packaging | Open | Fresh install manifest, recovery, dependency/licensing audit and final modern host qualification |

Keep the currently functioning desktop available. No runtime write for documentation. No imposed visual theme, raw keyboard listeners, unnecessary extra services or standalone compositor. No forced reboot/logout.

[Previous version and historical notes](https://github.com/NeilRuffell/UnityPlasma/blob/f3404f6857062049a45a75049e853ee23e215d40/docs/roadmap.md).
