# kde-activity-switcher

A compact picker pops up instantly in the middle of the screen, the way the classic Windows XP Alt+Tab switcher did. Your eyes never leave the centre: one small row shows where you are, where you came from and where you are going, and the switch happens as fast as you release the key.

MRU-based KDE Activity switcher with a visual overlay. Press `Super+TAB` to open the picker; re-press `TAB` with `Super` still held to advance the selection; release `Super` to commit the switch.

![Picker overlay: three activities, the third one (XLand) selected](docs/picker-overlay.png)

Target environment: Kubuntu 26.04 / KDE Plasma 6.6 / Qt 6 / Wayland session.

## How it works on Wayland

- `HotkeyController` registers `Super+TAB` with KGlobalAccel (KWin): each Tab press arrives as a shortcut activation, each Tab release as `globalShortcutActiveChanged(false)`.
- `PickerOverlay` is a LayerShellQt surface on the overlay layer with exclusive keyboard, so it is visible on every desktop and activity, and it receives the `Super` release.
- `ActivityService` switches with `org.kde.ActivityManager` `SetCurrentActivity`. The KWin script `shareddesktopacrossactivities` (chezmoi `dotfilez`) keeps the current virtual desktop across the switch.

## Dependencies

```
sudo apt install qt6-base-dev libkf6globalaccel-dev liblayershellqtinterface-dev cmake g++
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build -j
```

Binary: `build/kde-activity-switcher`.

## Before the first run

Plasma's own "Walk through activities" (plasmashell) owns `Meta+Tab` by default. Clear it in System Settings → Keyboard → Shortcuts, otherwise the switcher exits with "Super+Tab is taken by another global shortcut".

## Run

```
./build/kde-activity-switcher
QT_LOGGING_RULES="kas.hotkey.debug=true" ./build/kde-activity-switcher   # print every chord event
```

## Smoke modes

```
./build/kde-activity-switcher --list-screens       # prints one line per monitor (Wayland output names)
./build/kde-activity-switcher --probe-activities   # prints running activities + current
```

## Tests

```
cd build && ctest --output-on-failure
```

## Install

```
cmake --install build                                          # installs ~/.local/bin/kde-activity-switcher
cp build/kde-activity-switcher.desktop ~/.config/autostart/
```

Log out / log in — it starts automatically in KDE autostart phase 2.

## Changing the on-release composition (SRP hook)

Edit `src/ActivitySwitcherApp.cpp` → function `wire()` → the `sm_.addOnRelease(...)` block near the bottom.

Each line is independent and receives the frozen selected `Activity`. Comment out a line to drop that reaction; add a line with your own function to extend the composition.

## Troubleshooting

- **"Another instance is already running"** → a previous process is alive. `pgrep -af kde-activity-switcher` and kill if stale.
- **"Super+Tab is taken by another global shortcut"** → free `Meta+Tab` in System Settings → Shortcuts (see "Before the first run").
- **"Overlay got no keyboard focus"** → the compositor did not give the overlay the keyboard; the chord was committed as a quick tap.
- **Overlay appears on the wrong monitor** → edit `AppConfig::targetScreenName` in `src/AppConfig.hpp` to match the `--list-screens` name, rebuild.
- **`qt.qpa.services: Failed to register with host portal`** at startup → harmless; the desktop portal has no `.desktop` app entry for `kde-activity-switcher`.
