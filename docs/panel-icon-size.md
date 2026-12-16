# Shared top-panel icon size

Status: in main. Physically accepted by the operator on 16 December 2026 at runtime `a9d8d2c610439a2e55f070ea75922fc7df92e293`: the host fixture passed at all five scales, the shell-only update kept KWin and existing windows, and the operator accepted the appearance. Evidence is the operator's report; the ZIP was not uploaded for inspection here. Fixture limitation, not an established runtime defect: the fixture logs warn that the generated panel background PNG is missing, because the fixture copies the panel QML without the staged `generated/` strips.

## Historical source evidence

Reference: Unity 7.4.5 `unity_7.4.5+16.04.20190312.orig.tar.gz`, SHA256 `8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150` (same pinned package as `tools/stage-launcher.py` and `docs/panel-window-drag.md`), from `archive.ubuntu.com/ubuntu/pool/main/u/unity/`.

- `panel/PanelIndicatorEntryView.cpp`, `PanelIndicatorEntryView::Refresh()`:
  `int icon_size = RawPixel((type_ != DROP_DOWN) ? 22 : 10).CP(dpi_scale);`
  The pixbuf is then looked up with `GTK_ICON_LOOKUP_FORCE_SIZE` and loaded by `gdk_pixbuf_new_from_file_at_size(filename, -1, size, ...)`: height fixed at the icon size, width from the image's own aspect ratio. A pixbuf whose height equals the requested size is treated as scalable and divided back by `dpi_scale`, so the size is in device-independent pixels.
- Every indicator entry in the panel goes through this view: the native indicators (network, sound, power, session, datetime) and application indicators, which is how Unity showed StatusNotifierItems (indicator-application). The value 10 applies only to the overflow drop-down arrow, which UnityQt does not have.
- `unity-shared/PanelStyle.cpp`: `BASE_PANEL_HEIGHT = 24`, scaled per monitor. The icon size is a separate constant and does not derive from the panel height.
- `panel/PanelIndicatorEntryView.cpp`: entry padding 5 (`PanelIndicatorsView.h` default) and `DEFAULT_SPACING = 3` between icon and label. Hit areas come from padding plus content, not from the icon constant.
- `panel/PanelTray.cpp` sizes the legacy XEmbed `NaTray` to the panel height. That is the old system-tray protocol, not StatusNotifierItem; UnityQt has no XEmbed tray.

Conclusion: one authentic default, **22 DIP**, for every indicator, application-indicator (tray) and session icon.

## Implementation

- `PanelSurface.qml` owns `property int panelIconSize: 22`, the single source of truth.
- `StandalonePanel.qml`: the session icon, native indicator icons, themed tray icons (`Kirigami.Icon`) and tray pixmaps (`Image`, `PreserveAspectFit`) all bind `width`/`height` to `surface.panelIconSize`. The previous hardcoded 16 (indicators, session) and 20 (tray) are gone.
- `SessionControls.qml` (containment path) takes `iconSize` through a `Binding` from `PanelSurface`.
- Each icon carries `objectName: "unityPanelIcon"` for the fixture.
- Unchanged: 24 DIP indicator, tray and session cells; slot widths and spacing; 24 DIP panel height; native icon theme resolution (Kirigami/QIcon); image provider sources; aspect handling; menus, tooltips, activation and drag exclusions. No application- or icon-specific rule.

### Deviations kept deliberately

- Hit areas stay 24 DIP square. Unity's entries were icon width plus 2×5 padding (32 DIP for a square icon). Changing that would change spacing, which this task excludes.
- Non-square pixmaps fit inside a 22×22 box. Unity fixed the height and let the width grow. Kept as is to preserve existing tray layout; the 2:1 fixture case renders 22×11.
- Icon pixels follow the user's native icon theme. With Ubuntu's historical theme a 22 px panel icon has about 16 px of visible glyph; other themes differ, which is expected under the appearance policy.

## Verification

### Cloud offscreen fixture (`tests/panel-icon-test.cpp`)

Real `StandalonePanel.qml`/`PanelSurface.qml` with mock indicator and tray backends: two native indicators, one themed tray icon, one 48×24 tray pixmap, the session icon. Run on the extracted Kubuntu 26.10 Qt 6.11 / Kirigami runtime (`tools/cloud-verify/run-icon-test.sh`, Breeze icons) at QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2: 17/17 checks PASS at each scale.

- default is 22; all 5 icons found and exactly 22×22 DIP, vertically centred in the 24 DIP panel;
- Kirigami painted size within the box for each themed icon;
- tray pixmap measured in the rendered frame: 22×11, 27×13, 33×17, 39×19 and 44×22 device pixels (aspect and DPR preserved);
- setting `panelIconSize` to 16, 24 and back to 22 resizes every icon, while panel height, slot geometry and every hit cell stay identical.

Mutation: one tray icon reverted to `20` made 5 checks FAIL. `panel-drag-test` regression PASS at DPR 1 and 2.

Limits: fixture evidence only. The fixture has no staged panel background (`generated/panel-*.png` missing warning). Themed Breeze icon pixels did not show up in the cloud software-rendered frame, so their sizes come from item geometry and Kirigami's painted size, not from pixels. Physical appearance needs the operator check.

### Physical check

Shell-only change: `bash update-standalone.sh`, no re-login, then `bash qualify-standalone-panel-icons.sh`. The script refuses unless the installed revision equals the checkout. It runs the host fixture at five scales, takes one Spectacle full-screen capture, records the icon theme and output scales, and asks three questions. Evidence: `~/unityplasma-standalone-panel-icons-*.zip`.
