# Roadmap and acceptance gates — 15 December 2026

Current runtime `fe76caf55ff7c8eb5a2df3ccf79d1cb5e36f6d00`; [status and evidence](status.md). This roadmap supersedes the older sequence. HUD is implemented as the final major feature, and its actual application action and desktop dismissal are physically verified.

| Work | Status | Next acceptance |
|---|---|---|
| Standalone native core | Single-monitor baseline passed | Regression only when affected |
| Guarded live updates | Physical pass; controlled rollback passed at earlier revision | Physically exercise exact KIO-helper exemption and spontaneous failure recovery |
| Native Super / Alt HUD | Keyboard activation and real application action passed | Preserve configurable native routing; stock Plasma return |
| Panel drag-to-restore (maximized window via top panel) | In main; physically qualified (single monitor) | Multi-monitor and mixed-DPI qualification with the monitor work; regression only when affected; see [panel-window-drag.md](panel-window-drag.md) |
| Launcher virtual-desktop isolation | In main; physically qualified (single monitor) | Per-output desktops, multi-monitor and mixed DPI with the monitor work; regression only when affected; see [launcher-desktop-isolation.md](launcher-desktop-isolation.md) |
| Desktop icons and native interaction | Inline rename and bounded desktop grid candidate; cloud 280/280, new physical UX gate pending | Exact named fixture copy/Trash check, inline rename interaction and complete usable bounds; executable trust and multi-output deferred; [candidate](desktop-ux.md) |
| Visual refinement | Open | Operator-selected issues, matched geometry/font/DPR captures; no generic style overrides |
| Physical multi-monitor | Deferred | Panel drag-to-restore across outputs and mixed DPI; launcher desktop isolation with per-output virtual desktops; external attach/detach, rearrangement, mixed DPI, reserved areas, task mapping, launcher/indicator policy, native display/gesture controls |
| Login/logout & normal Plasma | Open | Explicit operator-approved session transition, route cleanup, stock config and launcher shortcut preservation |
| Performance | Short sample only | Longer idle/interactive, real compositor process, GPU and comparable stock Plasma baseline |
| Release packaging | Open | Fresh install manifest, recovery, dependency/licensing audit and final modern host qualification |

Keep the currently functioning desktop available. No runtime write for documentation. No imposed visual theme, raw keyboard listeners, unnecessary extra services or standalone compositor. No forced reboot/logout.

[Previous version and historical notes](https://github.com/NeilRuffell/UnityPlasma/blob/f3404f6857062049a45a75049e853ee23e215d40/docs/roadmap.md).
