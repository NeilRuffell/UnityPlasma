# Panel typography: clock, title and global menu

Status: candidate on `claude/clock-typography`. The operator accepted the clock (11 pt regular, second candidate `d548893`) in a physical run on 16 December 2026. That acceptance is the operator's report; the archive was not uploaded. The title and global-menu labels now follow the same rules and still need physical acceptance. Do not merge before it has it.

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
| Family | System general font (Ubuntu by default) | `Application.font` family | unchanged; native family kept |
| Size | 11 pt (Xenial `font-name="Ubuntu 11"`) | native size (10 pt on the host) | 11 pt (`labelPointSize`, shared with menu labels) |
| Weight | Regular | native weight | explicit regular (`Font.Normal`) |
| Colour | `#dfdbd2` | `#dfdbd2` | unchanged |
| Outline | 1 px `#333`, four sides | none | added, matching the title's existing outline |
| Vertical | `floor((24 - h) / 2)` | anchor centre, which Qt already rounded to the same value in the fixture (y = 4 for h = 15) | explicit Unity formula, independent of Qt's anchor rounding |

The first candidate (`cd0c08d`) only added the outline and kept the native size, reading Unity's rule as "use the system font". The operator directed that size and weight match Unity, and only the family stay native. The second candidate sets the clock to 11 pt regular in the native family. The fixture-only historical glyph path (`useSystemFonts: false`, Ubuntu 13 px) is unchanged. The operator then asked for the title to match as well; see the title section below.

Not changed: icon size, spacing, slot widths, clock position in the row, the menu MouseArea and panel height. The outline copies are children drawn below the label (`z: -1`) and don't change its size.

## Verification

### First candidate `cd0c08d`, physical run

`unityplasma-standalone-clock-XGcKPbXi.zip` (8,480,519 bytes, SHA256 `ab482d01179f3e725b44152abe659b2a790462040d58566a62c9b30e12b898e5`, 20 entries, CRC clean, exit 0). Source and installed revision `cd0c08d…`. Host fixture PASS at all five scales. Shell-only update `unityplasma-standalone-live-update-W8c0Ieax.zip` (15,450 bytes, SHA256 `ad43117e2552b8cd3bb4dc04a6d41c2d686b40c582e7e19d0e0fbe6b4d4e25ae`, exit 0): KWin PID and owner unchanged, window identities identical. The host now has two outputs: eDP-2 at scale 1.5 and HDMI-A-1 at 1.75.
- The capture shows the outline rendered and the clock centred.
- Measured against Ubuntu 0.83 TTFs rasterised by PIL, so this is approximate, not a matched Unity capture: the clock digits are about 10 pt Ubuntu Regular (62 px wide at 2× against 67 for 10 pt and 73 for 11 pt). The title is about 10 pt Ubuntu Bold. So the host's general font is about 10 pt, one point under Unity's default.
- Operator: menus PASS. Outline, font and centring: "match Unity" weight and size. This led to the second candidate.

### Second candidate, cloud offscreen fixture

`tests/panel-icon-test.cpp`, which now also covers the clock, run on the 26.10 Qt 6.11 / Kirigami runtime at QT_SCALE_FACTOR 1, 1.25, 1.5, 1.75 and 2. 22/22 PASS at each scale:
- the clock font has the application's family at 11 pt, weight 400, not bold or italic;
- top = floor-centred;
- exactly four `#333` outline copies at ±1 px, with the same text and font, drawn below the label;
- the rendered frame contains both label-colour and dark outline pixels in the clock area;
- all 17 icon-size and layout-invariance checks still pass.

Mutations: main's `PanelSurface.qml` fails the outline and rendered-outline checks. The first candidate `cd0c08d` fails the 11 pt check. `panel-drag-test` PASS at DPR 1 and 2.

Limits: fixture only. The fixture has no staged panel background, so the outline was checked against a blank background, and the fixture logs warn that `generated/panel-*.png` is missing. Physical check: `bash update-standalone.sh`, then `bash qualify-standalone-clock.sh`. That gives `~/unityplasma-standalone-clock-*.zip`.

## Title

- Unity 7.4.5 `panel/PanelMenuView.cpp` draws the title with `GetFontDescription(TITLE)`, which is `decoration::Style::title_font()`.
- Xenial's `ubuntu-settings` 15.10.8 sets `titlebar-font='Ubuntu Bold 11'` and `titlebar-uses-system-font=false`.
- The title is centred with `(height - text height) / 2`. The existing floor-centred `titleGroup` placement and its four-sided `#333` outline stay unchanged.
- Before: `Application.font` family and size, bold (about 10 pt Ubuntu Bold on the host by capture measurement). After: native family, 11 pt, bold, not italic (`titlePointSize`).
- `qualify-native.sh`, the historical containment hook, now checks native family plus Unity sizes instead of equality with the application font size.
- Fixture: 24/24 PASS at DPR 1, 1.25, 1.5, 1.75 and 2, including `title-native-family-unity-11pt-bold`. The clock-only candidate `d548893` fails that check. `panel-drag-test` PASS at DPR 1 and 2.

## Global menu labels

- Unity 7.4.5 `panel/PanelMenuView.cpp` adds each menu entry as `PanelIndicatorEntryView(entry, MENU_ENTRIES_PADDING = 6, MENU)`.
- `GetFontDescription(MENU)` returns the same font as `INDICATOR`, Xenial "Ubuntu 11" regular. Entries go through the same `DrawEntryContent`, so they get the same `y = (height - h) / 2` and the same `.unity-panel` outline.
- Before: `Application.font` (native size and weight), centred by anchors, no outline. After: `PanelSurface.nativeLabelFont` (native family, 11 pt, regular), the label at x = 6 and floor-centred, and a four-sided `#333` outline. The entry width is still label + 2 × 6 padding, as in Unity. Wider 11 pt text makes entries wider; the drag area follows `menuRow.width` automatically.
- Colours and hover/selected highlights are unchanged. Disabled labels keep `#807d78`.
- Deviation: Unity changed the text shadow on hovered or open entries (`.menubar .menuitem:hover`). Here the outline stays the same in every state.

## Other panel text

- Window controls are Unity artwork, not text.
- Tooltips and the drop-down menus are native Qt Quick Controls and QMenu, kept native under the native-controls rule.
- The fixture-only glyphs (`useSystemFonts: false`) are unchanged.
- There is no other text in the panel.

## Combined fixture

`tests/panel-icon-test.cpp`, now with one active window and three menu entries (one disabled): 29/29 PASS at DPR 1, 1.25, 1.5, 1.75 and 2. That is the icon, clock and title checks plus 3 menu typography checks and a rendered menu outline check. Mutation: menu labels back on `Application.font` fail all 3 menu checks (9 pt, y 4). `panel-drag-test`, which covers menu entries and drag bounds, PASS at all five scales.
