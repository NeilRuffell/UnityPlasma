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
    add_executable(unityqt-shell-probe standalone/shell-probe.cpp)
    target_link_libraries(unityqt-shell-probe PRIVATE Qt6::Quick Qt6::Widgets LayerShellQt::Interface)
    add_executable(unityqt-window-fixture standalone/window-fixture.cpp)
    target_link_libraries(unityqt-window-fixture PRIVATE Qt6::Widgets)
endif()
