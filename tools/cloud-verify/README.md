# Cloud verification harness (no installation, no KWin runtime)

For agent sessions without the Kubuntu host. Extracts Kubuntu 26.10 (`stonking`)
packages into a sysroot and compiles/links against them; runs the offscreen
panel-drag fixture on the extracted Qt runtime through its own dynamic loader.
Evidence level: compilation/linking and offscreen fixture only.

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
