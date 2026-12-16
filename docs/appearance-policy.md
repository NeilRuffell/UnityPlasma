# Appearance ownership — current policy

Keep native Qt system/application styles, icon themes, fonts, cursor, decoration and display settings. Standard menus, buttons, fields, scrollbars and tooltips use native application styling. Only UnityQt-specific layout and shell-specific original artwork/composition are custom. Do not force an icon theme, desktop wallpaper, font installation, or historic application style.

The native wallpaper picker writes only UnityQt's own configuration; it permits clear/fallback and does not alter Plasma wallpaper settings. The launcher and Dash use a conservative wallpaper-derived tint, with no claim to reproduce a historical color algorithm or live blur. HUD uses the same overlay and native controls. Physical wallpaper, tint and persistence passed; missing-image fallback remains unverified physically.

Visual refinement remains operator-directed; use matched geometry, typography, native style and output/DPR captures before comparing specific details. No unmeasured fidelity score or complete visual-match claim.

---

## Historical record — superseded where inconsistent

The material below is preserved as dated evidence. Do not execute old commands or interpret old pending/pass statements as current status. See [current status](status.md).

# Appearance ownership and font qualification

Operator scope: application icon theme remains native user/distro choice; no historical icon-theme integration. Wallpaper may be an optional customizable initial default. Ubuntu fonts may be initial defaults if installed already; do not install or require them or override existing preferences. Cursor, application colors/styles, decoration selection, pinned/default apps and display settings remain native/user-configurable. Preserve original Unity shell artwork (including Dash emblem, launcher markers/backplates and controls), layout, hierarchy, interaction and visual composition. Production session initialization remains unimplemented.

## Font experiment evidence

Archive unityplasma-preview-88POwDYo.zip; SHA256 a6119bc43573a6bf20a5976ee87e3229ca3c7cbfaa706214f52339e62edea3e9; 21 entries, CRC clean, revision d68b0f30cbabe8ad1d00952128b23ef07dec27a0, no dirty status lines. Build including font-probe completed; 13 fonts staged per log. Offscreen exact-table checks failed: resolved Noto Sans Regular, Noto Sans Bold and Noto Sans Regular instead of original Ubuntu/Ubuntu Mono. Outer/native exit 1; font-defaults.ini empty. No nested startup, Wayland font probe or desktop captures. The only PNG is the original wallpaper, decoded 4096x2304 and its SHA256 matches earlier pin. No new wallpaper runtime qualification. Cause of Fontconfig resolution not established.

## Candidate

Native panel uses Application.font with bold title and no fixture-only fractional stretch. Dash inherits application family/size with relative role sizes. Historical panel fixture remains available; pinned-font experiment remains optional and known-failing. Preview checks installed font availability and resolved family/weight with QFontDatabase/QFontInfo, then writes corresponding Qt serialized default roles only in fresh private kdeglobals if none exists. Missing fonts retain native defaults; no font installation or host preference writes. Qt Quick 6.11 Application.font and KDE plasma-integration v6.7.5 font settings are the relevant APIs. Native title currently follows general font with bold role rather than separate WM activeFont; large text layout and live font changes require further testing. The preview logs native title/clock property comparison in plasmashell.log; inspect it independently of preview exit status. Dash regression and production defaults remain outstanding. No host tests performed for this candidate. No main merge.


Operator correction: standard controls MUST use native application style. Custom QML menu renderer retired, replaced by QMenu/QAction/QActionGroup with recursive submenu import, native keyboard/hover/check state/placement/dismissal. Dash search and close button use unmodified standard Qt Quick Controls; Unity-specific composition and art retained. Next `bash qualify-standalone-native-controls.sh` batches recursive native menus, check state, real private nested compositor pointer/keyboard input, Escape/outside-click/close dismissal, guarded dispatch and all affected prior gates. No main merge or install; source candidate not yet compiled or tested.
