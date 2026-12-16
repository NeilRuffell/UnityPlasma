# Panel clock typography

Status: candidate on `claude/clock-typography`. Cloud offscreen fixture passes. Physical appearance is not yet accepted; do not merge before it is.

## Historical source evidence

- Unity 7.4.5 `unity_7.4.5+16.04.20190312.orig.tar.gz`, SHA256 `8e8efc3a0e11067bdc140673abac1c87725a2ef87b3449d6dbf0ced7f2680150`.
  - The clock is the indicator-datetime label. It is drawn by `panel/PanelIndicatorEntryView.cpp`, like every other indicator label.
  - Font: `panel::Style::GetFontDescription(INDICATOR)` (`unity-shared/PanelStyle.cpp`) returns `decoration::Style::font()`, which `unity-shared/DecorationStyle.cpp` takes from the system GTK font (`theme_settings->font()`). It is not the titlebar font. Pango resolution is `96 * text-scaling-factor`.
  - Vertical position (`DrawEntryContent`): `y = (height - extents.height) / 2` in integer logical pixels, where `extents` is the Pango logical size. Horizontal padding is 5.
  - Rendering goes through `gtk_render_layout` with the panel style context. That context has the `unity-panel`, `menubar` and `menuitem` classes.
- Ubuntu 16.04 default font: `ubuntu-settings_15.10.8_all.deb`, the version in `xenial/main` Sources, SHA256 `cbb05b3b537f053e9b421dcff6c3bb3b8bd6e3ba82eee865c8567db90fef03df`. Its `10_ubuntu-settings.gschema.override` sets `font-name="Ubuntu 11"`, regular weight; `titlebar-font='Ubuntu Bold 11'` applies only to the title.
- Ambiance theme: `light-themes_14.04+16.04.20160415-0ubuntu1_all.deb`, SHA256 `2da7394bdf41800004feb9d452d2a8370d98def7d279187188e12655e43f8887`. In `gtk-3.0/apps/unity.css`, `.unity-panel` sets `color: @dark_fg_color` (`#dfdbd2`) and `text-shadow: 1px 0 #333, -1px 0 #333, 0 1px #333, 0 -1px #333`. That file is imported after `gtk-widgets.css`, so it overrides `.menuitem { text-shadow: none }` and `.menubar`, which have equal specificity. No later panel rule resets it.

Result: the Unity 7 clock was the general UI font at its own size, regular weight, `#dfdbd2`, with a four-sided 1 px `#333` outline, top-aligned at the floor of the centred position.

## Comparison with the previous implementation

| Property | Unity 7.4.5 | Before | After |
|---|---|---|---|
| Family and size | System general font (Ubuntu 11 by default) | `Application.font` (native) | unchanged; native preference kept |
| Weight | Regular | Regular | unchanged |
| Colour | `#dfdbd2` | `#dfdbd2` | unchanged |
| Outline | 1 px `#333`, four sides | none | added, matching the title's existing outline |
| Vertical | `floor((24 - h) / 2)` | anchor centre, which Qt already rounded to the same value in the fixture (y = 4 for h = 15) | explicit Unity formula, independent of Qt's anchor rounding |

So the one visible discrepancy was the missing outline. Size and weight already followed Unity's rule, which is "use the system font", by using the native font. Kubuntu's default size differs from Ubuntu's 11 pt, and that difference is a native preference under the appearance policy. The fixture-only historical glyph path (`useSystemFonts: false`, Ubuntu 13 px) is unchanged.

Not changed: icon size, spacing, slot widths, clock position in the row, the menu MouseArea and panel height. The outline copies are children drawn below the label (`z: -1`) and don't change its size.

## Verification

Cloud offscreen fixture: `tests/panel-icon-test.cpp`, which now also covers the clock, run on the 26.10 Qt 6.11 / Kirigami runtime at QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2. 22/22 PASS at each scale:
- the clock font equals the application font (family, point size, weight, not bold);
- top = floor-centred;
- exactly four `#333` outline copies at ±1 px, with the same text and font, drawn below the label;
- the rendered frame contains both label-colour and dark outline pixels in the clock area;
- all 17 icon-size and layout-invariance checks still pass.

Mutation: main's `PanelSurface.qml` fails 2 checks, the outline and the rendered outline. `panel-drag-test` PASS at DPR 1 and 2.

Limits: fixture only. The fixture has no staged panel background, so the outline was checked against a blank background, and the fixture logs warn that `generated/panel-*.png` is missing. Physical check: `bash update-standalone.sh`, then `bash qualify-standalone-clock.sh`. That gives `~/unityplasma-standalone-clock-*.zip`.

Follow-up, not in scope: the same `.unity-panel` outline applied to global-menu labels in Unity, and they don't have it here yet.
