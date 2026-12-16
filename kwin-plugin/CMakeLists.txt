# Built only against the exact installed KWin (kwin-dev). KWin rejects a plugin
# whose PluginFactory IID names another KWin version, so a mismatch fails closed.
cmake_minimum_required(VERSION 3.22)
project(unityqt-kwin-window-drag LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(ECM REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
# KWin::kwin links Qt6::Widgets (as KWin's own examples/plugin requires).
find_package(Qt6 CONFIG REQUIRED COMPONENTS Core DBus Widgets)
find_package(KWin REQUIRED)
add_library(unityqt-window-drag MODULE windowdrag.cpp metadata.json)
set_target_properties(unityqt-window-drag PROPERTIES PREFIX "" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/kwin/plugins")
target_link_libraries(unityqt-window-drag PRIVATE KWin::kwin Qt6::DBus)
