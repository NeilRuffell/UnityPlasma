# UnityPlasma
Native Unity 7 shell layer for KDE Plasma 6. Private development project.

Historical target: Ubuntu 16.04 Unity 7.4.5, package 7.4.5+16.04.20190312-0ubuntu1. Phase 1 is a fixed-layout top-panel rendering and containment-loading prototype, NOT a historically qualified design or working global menu.

From repository root:
```sh
bash qualify.sh
```
Upload the resulting evidence ZIP. It records source revision, package versions, historical archive acquisition, and Qt Quick captures at five scale factors. It never installs a panel into the host session. For a live fixture in an ordinary window, run `bash build.sh && ./build/panel-probe --preview`.

Read AGENTS.md and docs/development.md before changing source. Native nested containment integration, task tracking, indicators, launcher, Dash and HUD remain pending.
