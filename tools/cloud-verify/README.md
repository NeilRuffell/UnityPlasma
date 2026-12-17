# Cloud verification harness (no installation on any host)

For agent sessions without the Kubuntu host. Extracts Kubuntu 26.10 (`stonking`)
packages into a sysroot and compiles/links against them; runs the offscreen
panel-drag fixture on the extracted Qt runtime through its own dynamic loader.
Evidence levels: compilation/linking, offscreen fixture, and nested KWin
integration (headless `kwin_wayland --virtual` from the sysroot, private bus,
fake input confined to that private compositor).

    export UNITY_CLOUD_DIR=/path/to/scratch   # outside the repository
    mkdir -p $UNITY_CLOUD_DIR/apt && cd $UNITY_CLOUD_DIR/apt
    for s in stonking stonking-updates; do for c in main universe; do
      curl -sS https://archive.ubuntu.com/ubuntu/dists/$s/$c/binary-amd64/Packages.xz | xz -dc >> $s.pkgs; done; done
    python3 <repo>/tools/cloud-verify/sysroot.py . ../sysroot kwin-dev qt6-base-dev qt6-declarative-dev \
      liblayershellqtinterface-dev libkf6service-dev libkf6kio-dev libkf6globalaccel-dev libkf6config-dev \
      libwayland-dev libkirigami-dev qml6-module-org-kde-kirigami qml6-module-qtquick qml6-module-qtquick-controls \
      qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtquick-layouts qml6-module-qtqml \
      qml6-module-qtqml-workerscript qml6-module-qtqml-models qt6-qpa-plugins libqt6test6
    # Also extract with dpkg-deb -x into ../sysroot: libc6 libstdc++6 libgcc-s1 qt6-base-dev-tools
    # qt6-declarative-dev-tools libwayland-bin plasma-wayland-protocols extra-cmake-modules
    tools/cloud-verify/build-plugin.sh; tools/cloud-verify/build-shell.sh
    SCALES="1 1.25 1.5 1.75 2" tools/cloud-verify/run-drag-test.sh

The project CMake is not used here (Qt tool targets reference host paths);
the host scripts perform the real CMake builds.

## Nested KWin integration (panel drag)

Additionally extract into the sysroot: `kwin-wayland kwin-common dbus-daemon dbus-bin
qt6-wayland layer-shell-qt libqt6waylandclient6` (and their library dependencies);
XKB data comes from the container's `/usr/share/X11/xkb`. Then assemble a BIN directory:

    B=$UNITY_CLOUD_DIR/bin; mkdir -p $B
    cp $UNITY_CLOUD_DIR/build-plugin/uqd-g++.so $B/unityqt-window-drag.so
    cp $UNITY_CLOUD_DIR/build-shell/release/release $B/
    # fixture: g++ standalone/window-fixture.cpp against sysroot Qt6Widgets -> $B/fixture
    # driver:  gcc tools/cloud-verify/drag-driver.c build-shell/unity-fake-input.c -lwayland-client -lm -> $B/drag-driver
    # stage:   $B/stage/{panel,launcher} = containments/* + standalone/Standalone*.qml,
    #          tools/stage-panel.py on panel, an empty generated/assets.js for the launcher
    tools/cloud-verify/nested-panel-drag.sh $B $UNITY_CLOUD_DIR/nested-run

Phases: `unityqt` (plugin path + gate: three gestures, Escape cancel, refusals),
`gate-off` (path without the UnityQt variable) and `stock` (no path). Checked by
`tools/check-panel-drag.py --nested`. The minimal stage has no launcher art, so
`UNITYQT_RELEASE_READY` is not awaited; only the panel is under test.

## Persistent global menu layout

Offscreen fixture (real panel QML, mock backends, production visibility rules).
It writes review captures to `$UNITY_CLOUD_DIR/build-menulayout/layout-<scale>-*.png`:

    SCALES="1 1.25 1.5 1.75 2" tools/cloud-verify/run-menu-layout-test.sh

Application name resolver: the port of Plasma 6.7.5 libtaskmanager's window
resolver on the real KService (private fixture XDG directories, helper
processes), compared case by case with the real libtaskmanager. Needs
`libkf6service-dev` and `libtaskmanager6` from sysroot.py, plus
`plasma-workspace-dev` extracted with `dpkg-deb -x` (sysroot.py skips `plasma*`).
For `build-shell.sh`, Qt's `mkspecs/linux-g++` and `common/posix`
`qplatformdefs.h` are fetched from qtbase v6.11.2 because the 26.10 packages
omit them:

    tools/cloud-verify/run-application-identity-test.sh

## Launcher virtual-desktop isolation

Offscreen fixture (real launcher QML, five scales, then five mutated copies that
must fail):

    tools/cloud-verify/run-launcher-desktop-test.sh

Nested KWin (three desktops, five fixture windows, D-Bus and Ctrl+Meta+arrow
switches, moves, all-desktops). Needs `gdbus` on the container. BIN holds
`release` (build-shell), `desktop-fixture` (`tests/desktop-fixture.cpp` against
sysroot Qt6Widgets) and `key-driver` (`key-driver.c` + build-shell's
`unity-fake-input.c`, `-lwayland-client`); the stage is assembled by the script:

    tools/cloud-verify/nested-launcher-desktops.sh $BIN $UNITY_CLOUD_DIR/nested-launcher

Checked by `tools/check-launcher-desktops.py`. Window placement goes through
`tools/live-desktop-fixture.py`, the helper the physical script uses.

## Shared top-panel icon size

Additionally extract `breeze-icon-theme` and `qt6-svg-plugins` with `dpkg-deb -x` into the sysroot, then
`SCALES="1 1.25 1.5 1.75 2" tools/cloud-verify/run-icon-test.sh`. See [panel-icon-size.md](../../docs/panel-icon-size.md).

Launcher tooltips and quicklists, offscreen (geometry and chrome at DPR 1–2,
quicklist content, KIO desktop actions, pins, LauncherEntry/D-BusMenu exporter on
a private dbus-daemon, real launcher QML with the real popup host):

    tools/cloud-verify/run-launcher-popups-test.sh

Nested KWin (scale 1 and 1.5): BIN holds `release`, `desktop-fixture` and
`drag-driver` (`drag-driver.c`; `-` reads commands from stdin so one fake pointer
persists for a whole phase). Checked by `tools/check-launcher-popups.py --nested`:

    tools/cloud-verify/nested-launcher-popups.sh $BIN $UNITY_CLOUD_DIR/nested-popups

## Launcher icon reordering

Offscreen fixture (real launcher QML, five scales, then seven mutated copies
of LauncherSurface.qml that must fail):

    tools/cloud-verify/run-launcher-reorder-test.sh

Nested KWin with the real Wayland drag and drop, plus a baseline/candidate
cost comparison under identical input. BIN holds `launcher-reorder-nested`
(`tests/launcher-reorder-nested.cpp` + moc of `tests/launcher-reorder-mocks.h`
against sysroot Qt6Quick and `-lLayerShellQtInterface`) and `drag-driver`.
BASELINE_UI is a directory with main's LauncherSurface.qml,
StandaloneLauncher.qml and an empty `generated/assets.js`. kwin_wayland needs
the Depends of `kwin-wayland` and `kwin-common` resolved into the sysroot
(`sysroot.py` with those dependency names).

    tools/cloud-verify/nested-launcher-reorder.sh $BIN $BASELINE_UI $UNITY_CLOUD_DIR/nested-reorder

## Plasma application actions in quicklists

Additionally extract `libplasmaactivitiesstats-dev libplasmaactivities-dev kactivitymanagerd
libqt6sql6-sqlite libkf6pulseaudioqt-dev pulseaudio pulseaudio-utils qt6-base-private-dev` (sysroot.py),
and copy only `usr/lib/x86_64-linux-gnu/qt6/qml/org/kde/plasma/private/mpris` from the
`plasma-workspace` deb. If `mkspecs/linux-g++/qplatformdefs.h` is missing, take it and
`mkspecs/common/posix/qplatformdefs.h` from qtbase v6.11.2. Then:

    tools/cloud-verify/run-application-actions-test.sh

Five scales; per scale a private bus, the real kactivitymanagerd, a private PulseAudio
server with one pacat stream, and the real libkmpris QML module. See
[application-actions.md](../../docs/application-actions.md).
