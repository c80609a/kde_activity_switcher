cmake_minimum_required(VERSION 3.22)
project(kde-activity-switcher VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets DBus Test)
find_package(KF6GlobalAccel REQUIRED)
find_package(LayerShellQt 6 REQUIRED)

add_executable(kde-activity-switcher
    src/main.cpp
    src/ActivityService.cpp
    src/MruModel.cpp
    src/PickerStateMachine.cpp
    src/HotkeyController.cpp
    src/PickerOverlay.cpp
    src/OverlayPositioner.cpp
    src/ActivitySwitcherApp.cpp
)
target_compile_options(kde-activity-switcher PRIVATE -Wall -Wextra)
target_link_libraries(kde-activity-switcher PRIVATE
    Qt6::Widgets Qt6::DBus KF6::GlobalAccel LayerShellQt::Interface)

install(TARGETS kde-activity-switcher RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The autostart entry points at the installed binary of this prefix.
configure_file(autostart/kde-activity-switcher.desktop
               ${CMAKE_BINARY_DIR}/kde-activity-switcher.desktop @ONLY)

enable_testing()
add_subdirectory(tests)
