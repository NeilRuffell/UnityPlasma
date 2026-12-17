cmake_minimum_required(VERSION 3.21)
project(UnityPlasma LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Quick Gui Qml Widgets DBus)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(PANEL_PACKAGE "${CMAKE_CURRENT_BINARY_DIR}/panel-package")
# Always stage from authoritative sources; the script only rewrites changed bytes.
add_custom_target(stage-panel ALL
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/stage-panel.py" "${PANEL_PACKAGE}"
    VERBATIM)
add_executable(panel-probe tests/panel-probe.cpp)
target_link_libraries(panel-probe PRIVATE Qt6::Quick Qt6::Gui Qt6::Qml)
add_dependencies(panel-probe stage-panel)
target_compile_definitions(panel-probe PRIVATE PANEL_QML="${PANEL_PACKAGE}/contents/ui/PanelSurface.qml")

set(LAUNCHER_PACKAGE "${CMAKE_CURRENT_BINARY_DIR}/launcher-package")
add_executable(launcher-probe tests/launcher-probe.cpp)
target_link_libraries(launcher-probe PRIVATE Qt6::Quick Qt6::Gui Qt6::Qml)
target_compile_definitions(launcher-probe PRIVATE LAUNCHER_QML="${LAUNCHER_PACKAGE}/contents/ui/LauncherSurface.qml")

add_executable(launcher-art tests/launcher-art.cpp)
target_link_libraries(launcher-art PRIVATE Qt6::Gui)

add_executable(window-probe tests/window-probe.cpp)
target_link_libraries(window-probe PRIVATE Qt6::Gui)

add_executable(menu-probe tests/menu-probe.cpp)
target_link_libraries(menu-probe PRIVATE Qt6::Widgets Qt6::DBus)

add_executable(dash-image-check tests/dash-image-check.cpp)
target_link_libraries(dash-image-check PRIVATE Qt6::Gui)

add_executable(output-probe tests/output-probe.cpp)
target_link_libraries(output-probe PRIVATE Qt6::Gui)

add_executable(font-probe tests/font-probe.cpp)
target_link_libraries(font-probe PRIVATE Qt6::Gui)

option(UNITY_CONFIG_NAMESPACE_TEST "Build private KConfig namespace adapter" OFF)
if(UNITY_CONFIG_NAMESPACE_TEST)
    find_package(KF6Config REQUIRED)
    add_library(unity-config-init SHARED session/config-init.cpp)
    target_link_libraries(unity-config-init PRIVATE KF6::ConfigCore Qt6::Core)
endif()

# Standalone shell qualification; existing legacy targets remain reproducible.
option(UNITY_STANDALONE_TEST "Build UnityQt independent Wayland surfaces" OFF)
if(UNITY_STANDALONE_TEST)
    find_package(LayerShellQt REQUIRED)
    find_package(KF6Service REQUIRED)
    find_package(KF6CoreAddons REQUIRED)
    find_package(KF6KIO REQUIRED)
    find_package(KF6GuiAddons REQUIRED)
    find_package(KF6Config REQUIRED)
    # Compositor blur behind Unity popups (KWindowEffects), as Unity's blurred
    # CairoBaseWindow background; without it the documented opaque tint is used.
    find_package(KF6WindowSystem QUIET)
    # Plasma's recent-documents source for launcher quicklists (optional; the
    # quicklist omits recent documents without it, see docs/application-actions.md).
    find_package(PlasmaActivitiesStats QUIET)
    # KActivities::Consumer: the persistent current-activity tracker that the
    # recent-documents query is resolved against.
    find_package(PlasmaActivities QUIET)
    # Per-application audio streams for the quicklist Mute row (optional).
    find_package(KF6PulseAudioQt QUIET)
    function(unityqt_application_actions target)
        if(TARGET KF6::PulseAudioQt)
            target_link_libraries(${target} PRIVATE KF6::PulseAudioQt)
            target_compile_definitions(${target} PRIVATE UNITYQT_HAVE_PULSEAUDIO_QT)
        endif()
        if(TARGET Plasma::ActivitiesStats AND TARGET Plasma::Activities)
            target_link_libraries(${target} PRIVATE Plasma::ActivitiesStats Plasma::Activities)
            target_compile_definitions(${target} PRIVATE UNITYQT_HAVE_ACTIVITY_STATS)
        endif()
    endfunction()
    enable_language(C)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
    find_package(PlasmaWaylandProtocols REQUIRED)
    find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
    set(protocol_xml "${PLASMA_WAYLAND_PROTOCOLS_DIR}/plasma-window-management.xml")
    set(protocol_header "${CMAKE_CURRENT_BINARY_DIR}/unity-window-protocol.h")
    set(protocol_code "${CMAKE_CURRENT_BINARY_DIR}/unity-window-protocol.c")
    add_custom_command(OUTPUT "${protocol_header}" "${protocol_code}"
        COMMAND "${WAYLAND_SCANNER}" client-header "${protocol_xml}" "${protocol_header}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${protocol_xml}" "${protocol_code}"
        DEPENDS "${protocol_xml}" VERBATIM)
    # Virtual desktop state (active desktop per output) on the same connection.
    # Not a restricted KWin interface: no desktop-entry authorization change.
    set(desktop_xml "${PLASMA_WAYLAND_PROTOCOLS_DIR}/plasma-virtual-desktop.xml")
    set(desktop_header "${CMAKE_CURRENT_BINARY_DIR}/unity-desktop-protocol.h")
    set(desktop_code "${CMAKE_CURRENT_BINARY_DIR}/unity-desktop-protocol.c")
    add_custom_command(OUTPUT "${desktop_header}" "${desktop_code}"
        COMMAND "${WAYLAND_SCANNER}" client-header "${desktop_xml}" "${desktop_header}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${desktop_xml}" "${desktop_code}"
        DEPENDS "${desktop_xml}" VERBATIM)
    set(fake_input_xml "${PLASMA_WAYLAND_PROTOCOLS_DIR}/fake-input.xml")
    set(fake_input_header "${CMAKE_CURRENT_BINARY_DIR}/unity-fake-input.h")
    set(fake_input_code "${CMAKE_CURRENT_BINARY_DIR}/unity-fake-input.c")
    add_custom_command(OUTPUT "${fake_input_header}" "${fake_input_code}"
        COMMAND "${WAYLAND_SCANNER}" client-header "${fake_input_xml}" "${fake_input_header}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${fake_input_xml}" "${fake_input_code}"
        DEPENDS "${fake_input_xml}" VERBATIM)
    add_executable(unityqt-shell-probe standalone/shell-probe.cpp
        standalone/native-menu.cpp standalone/native-menu.h
        "${fake_input_header}" "${fake_input_code}"
        standalone/window-backend.cpp standalone/window-backend.h
        standalone/application-catalog.cpp standalone/application-catalog.h
        standalone/application-identity.cpp standalone/application-identity.h
        standalone/menu-backend.cpp standalone/menu-backend.h
        standalone/tray-backend.cpp standalone/tray-backend.h
        standalone/indicator-backend.cpp standalone/indicator-backend.h
        standalone/workspace-backend.cpp standalone/workspace-backend.h
        standalone/wallpaper-controller.cpp standalone/wallpaper-controller.h
        standalone/desktop-files.cpp standalone/desktop-files.h
        standalone/unity-popup.cpp standalone/unity-popup.h
        standalone/launcher-popups.cpp standalone/launcher-popups.h
        standalone/application-actions.cpp standalone/application-actions.h
        standalone/activity-session.cpp standalone/activity-session.h
        standalone/trash-state.cpp standalone/trash-state.h
        "${protocol_header}" "${protocol_code}" "${desktop_header}" "${desktop_code}")
    set_target_properties(unityqt-shell-probe PROPERTIES AUTOMOC ON)
    unityqt_application_actions(unityqt-shell-probe)
    if(TARGET KF6::WindowSystem)
        target_link_libraries(unityqt-shell-probe PRIVATE KF6::WindowSystem)
        target_compile_definitions(unityqt-shell-probe PRIVATE UNITYQT_HAVE_WINDOW_EFFECTS)
    endif()
    target_include_directories(unityqt-shell-probe PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(unityqt-shell-probe PRIVATE PkgConfig::WAYLAND_CLIENT KF6::Service KF6::CoreAddons KF6::KIOGui KF6::KIOWidgets KF6::KIOFileWidgets KF6::GuiAddons KF6::ConfigCore)
    target_link_libraries(unityqt-shell-probe PRIVATE Qt6::Quick Qt6::Widgets Qt6::DBus LayerShellQt::Interface)
    # Release runtime shares the qualified surface composition and backends,
    # but does not compile the qualification input driver or file commands.
    find_package(KF6GlobalAccel QUIET)
    add_executable(unityqt-shell standalone/shell-probe.cpp
        standalone/shell-actions.cpp standalone/shell-actions.h
        standalone/native-menu.cpp standalone/native-menu.h
        standalone/window-backend.cpp standalone/window-backend.h
        standalone/application-catalog.cpp standalone/application-catalog.h
        standalone/application-identity.cpp standalone/application-identity.h
        standalone/menu-backend.cpp standalone/menu-backend.h
        standalone/tray-backend.cpp standalone/tray-backend.h
        standalone/indicator-backend.cpp standalone/indicator-backend.h
        standalone/workspace-backend.cpp standalone/workspace-backend.h
        standalone/wallpaper-controller.cpp standalone/wallpaper-controller.h
        standalone/desktop-files.cpp standalone/desktop-files.h
        standalone/unity-popup.cpp standalone/unity-popup.h
        standalone/launcher-popups.cpp standalone/launcher-popups.h
        standalone/application-actions.cpp standalone/application-actions.h
        standalone/activity-session.cpp standalone/activity-session.h
        standalone/trash-state.cpp standalone/trash-state.h
        "${protocol_header}" "${protocol_code}" "${desktop_header}" "${desktop_code}")
    set_target_properties(unityqt-shell PROPERTIES AUTOMOC ON)
    unityqt_application_actions(unityqt-shell)
    target_compile_definitions(unityqt-shell PRIVATE UNITYQT_RELEASE_RUNTIME)
    if(TARGET KF6::WindowSystem)
        target_link_libraries(unityqt-shell PRIVATE KF6::WindowSystem)
        target_compile_definitions(unityqt-shell PRIVATE UNITYQT_HAVE_WINDOW_EFFECTS)
    endif()
    target_include_directories(unityqt-shell PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(unityqt-shell PRIVATE PkgConfig::WAYLAND_CLIENT KF6::Service KF6::CoreAddons KF6::KIOGui KF6::KIOWidgets KF6::KIOFileWidgets KF6::GuiAddons KF6::ConfigCore
        Qt6::Quick Qt6::Widgets Qt6::DBus LayerShellQt::Interface)
    if(TARGET KF6::GlobalAccel)
        target_link_libraries(unityqt-shell PRIVATE KF6::GlobalAccel)
        target_compile_definitions(unityqt-shell PRIVATE UNITYQT_HAVE_GLOBAL_ACCEL)
    endif()
    add_executable(unityqt-window-fixture standalone/window-fixture.cpp)
    target_link_libraries(unityqt-window-fixture PRIVATE Qt6::Widgets)
    # Offscreen fixture for the maximized-window panel drag gesture (no KWin).
    find_package(Qt6 QUIET COMPONENTS Test)
    if(TARGET Qt6::Test)
        add_executable(desktop-files-test tests/desktop-files-test.cpp
            standalone/desktop-files.cpp standalone/desktop-files.h
            standalone/wallpaper-controller.cpp standalone/wallpaper-controller.h)
        set_target_properties(desktop-files-test PROPERTIES AUTOMOC ON)
        target_link_libraries(desktop-files-test PRIVATE Qt6::Test Qt6::Quick Qt6::Widgets
            KF6::KIOWidgets KF6::KIOFileWidgets KF6::GuiAddons KF6::ConfigCore)
        add_executable(panel-drag-test tests/panel-drag-test.cpp)
        set_target_properties(panel-drag-test PROPERTIES AUTOMOC ON)
        target_link_libraries(panel-drag-test PRIVATE Qt6::Quick Qt6::Test)
        # Offscreen fixture for the shared top-panel icon size (no KWin).
        add_executable(panel-icon-test tests/panel-icon-test.cpp)
        set_target_properties(panel-icon-test PROPERTIES AUTOMOC ON)
        target_link_libraries(panel-icon-test PRIVATE Qt6::Quick Qt6::Test)
        # Offscreen fixture for the persistent global menu layout (no KWin).
        add_executable(panel-menu-layout-test tests/panel-menu-layout-test.cpp)
        set_target_properties(panel-menu-layout-test PROPERTIES AUTOMOC ON)
        target_link_libraries(panel-menu-layout-test PRIVATE Qt6::Quick Qt6::Test)
        # Window app_id/PID to desktop entry resolution (panel application name).
        add_executable(identity-process-helper tests/identity-process-helper.c)
        add_executable(application-identity-test tests/application-identity-test.cpp
            standalone/application-identity.cpp standalone/application-identity.h)
        set_target_properties(application-identity-test PROPERTIES AUTOMOC ON)
        add_dependencies(application-identity-test identity-process-helper)
        target_include_directories(application-identity-test PRIVATE standalone)
        target_link_libraries(application-identity-test PRIVATE Qt6::Gui KF6::Service KF6::CoreAddons KF6::ConfigCore)
        # Host qualification only: shell resolver vs installed libtaskmanager.
        add_executable(identity-parity-probe tests/identity-parity-probe.cpp
            standalone/application-identity.cpp standalone/application-identity.h)
        set_target_properties(identity-parity-probe PROPERTIES AUTOMOC ON)
        target_include_directories(identity-parity-probe PRIVATE standalone)
        target_link_libraries(identity-parity-probe PRIVATE Qt6::Gui KF6::Service KF6::CoreAddons KF6::ConfigCore ${CMAKE_DL_LIBS})
        # Offscreen fixture for launcher virtual-desktop isolation (no KWin).
        add_executable(launcher-desktop-test tests/launcher-desktop-test.cpp)
        set_target_properties(launcher-desktop-test PROPERTIES AUTOMOC ON)
        target_link_libraries(launcher-desktop-test PRIVATE Qt6::Quick Qt6::Test)
        # Offscreen fixture for animated launcher pin reordering (no KWin).
        add_executable(launcher-reorder-test tests/launcher-reorder-test.cpp tests/launcher-reorder-mocks.h)
        set_target_properties(launcher-reorder-test PROPERTIES AUTOMOC ON)
        target_link_libraries(launcher-reorder-test PRIVATE Qt6::Quick Qt6::Test)
        # Offscreen fixture for Workspaces-icon wheel navigation (no KWin).
        add_executable(launcher-workspace-scroll-test tests/launcher-workspace-scroll-test.cpp tests/launcher-reorder-mocks.h)
        set_target_properties(launcher-workspace-scroll-test PROPERTIES AUTOMOC ON)
        target_link_libraries(launcher-workspace-scroll-test PRIVATE Qt6::Quick Qt6::Test)
        # Real-KWin (nested, private bus) workspace navigation order, wrapping,
        # single desktop and configuration changes through WorkspaceBackend.
        add_executable(workspace-navigation-test tests/workspace-navigation-test.cpp
            standalone/workspace-backend.cpp standalone/workspace-backend.h)
        set_target_properties(workspace-navigation-test PROPERTIES AUTOMOC ON)
        target_include_directories(workspace-navigation-test PRIVATE standalone)
        target_link_libraries(workspace-navigation-test PRIVATE Qt6::Widgets Qt6::DBus Qt6::Test)
        # Offscreen fixture for launcher tooltips and quicklists (no KWin):
        # geometry, chrome, content, KIO actions, pins, LauncherEntry exporter.
        add_executable(launcher-popups-test tests/launcher-popups-test.cpp
            standalone/unity-popup.cpp standalone/unity-popup.h
            standalone/launcher-popups.cpp standalone/launcher-popups.h
            standalone/application-actions.cpp standalone/application-actions.h
            standalone/application-catalog.cpp standalone/application-catalog.h)
        set_target_properties(launcher-popups-test PROPERTIES AUTOMOC ON)
        unityqt_application_actions(launcher-popups-test)
        target_include_directories(launcher-popups-test PRIVATE standalone)
        target_link_libraries(launcher-popups-test PRIVATE Qt6::Quick Qt6::Widgets Qt6::DBus Qt6::Test
            KF6::Service KF6::KIOGui KF6::KIOFileWidgets KF6::ConfigCore)
        if(TARGET KF6::WindowSystem)
            target_link_libraries(launcher-popups-test PRIVATE KF6::WindowSystem)
            target_compile_definitions(launcher-popups-test PRIVATE UNITYQT_HAVE_WINDOW_EFFECTS)
        endif()
        # Isolated Trash backend qualification (real KIO trash worker; destructive
        # only inside its sandbox, see qualify-standalone-launcher-trash.sh).
        add_executable(trash-state-test tests/trash-state-test.cpp
            standalone/trash-state.cpp standalone/trash-state.h)
        set_target_properties(trash-state-test PROPERTIES AUTOMOC ON)
        target_include_directories(trash-state-test PRIVATE standalone)
        target_link_libraries(trash-state-test PRIVATE Qt6::Widgets Qt6::Test KF6::KIOCore KF6::KIOWidgets KF6::ConfigCore)
        # Offscreen fixture for the generic Plasma application actions
        # (new instance, places, recent documents, MPRIS, audio mute).
        find_package(PlasmaActivities QUIET)
        if(TARGET Plasma::ActivitiesStats AND TARGET Plasma::Activities AND TARGET KF6::PulseAudioQt)
            add_executable(application-actions-test tests/application-actions-test.cpp
                standalone/unity-popup.cpp standalone/unity-popup.h
                standalone/launcher-popups.cpp standalone/launcher-popups.h
                standalone/application-actions.cpp standalone/application-actions.h
                standalone/activity-session.cpp standalone/activity-session.h
                standalone/application-catalog.cpp standalone/application-catalog.h)
            set_target_properties(application-actions-test PROPERTIES AUTOMOC ON)
            unityqt_application_actions(application-actions-test)
            target_include_directories(application-actions-test PRIVATE standalone)
            target_link_libraries(application-actions-test PRIVATE Qt6::Quick Qt6::Widgets Qt6::DBus Qt6::Test
                Plasma::Activities KF6::Service KF6::KIOGui KF6::KIOFileWidgets KF6::ConfigCore)
            if(TARGET KF6::WindowSystem)
                target_link_libraries(application-actions-test PRIVATE KF6::WindowSystem)
                target_compile_definitions(application-actions-test PRIVATE UNITYQT_HAVE_WINDOW_EFFECTS)
            endif()
        endif()
    endif()
    # libunity-style LauncherEntry/D-BusMenu exporter for physical qualification.
    add_executable(unityqt-launcher-entry-fixture tests/launcher-entry-fixture.cpp)
    target_link_libraries(unityqt-launcher-entry-fixture PRIVATE Qt6::DBus)
    # Plain windows with chosen app ids for launcher desktop qualification.
    add_executable(unityqt-desktop-fixture tests/desktop-fixture.cpp)
    target_link_libraries(unityqt-desktop-fixture PRIVATE Qt6::Widgets)
endif()
# The KWin panel-drag plugin is a separate project (kwin-plugin/), built only by
# install-kwin-window-drag.sh against the exact installed kwin-dev.
