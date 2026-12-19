# kde-activity-switcher

MRU-based KDE Activity switcher with a visual overlay. Press `Super+TAB` to open the picker; re-press `TAB` with `TAB` still held to advance the selection; release `Super` to commit the switch.

## Dependencies

```
sudo apt install qtbase5-dev libqt5x11extras5-dev libx11-dev cmake g++
```

Target environment: Kubuntu 20.04 / KDE Plasma 5.18 / Qt 5.12.8 / X11 session.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Binary: `build/kde-activity-switcher`.

## Run

```
./build/kde-activity-switcher
```

## Smoke modes

```
./build/kde-activity-switcher --list-screens       # prints 3 lines, one per monitor
./build/kde-activity-switcher --probe-activities   # prints running activities + current
```

## Tests

```
cd build && ctest --output-on-failure
```

## Install

```
sudo cmake --install build   # installs /usr/local/bin/kde-activity-switcher
cp autostart/kde-activity-switcher.desktop ~/.config/autostart/
```

Log out / log in — it starts automatically in KDE autostart phase 2.

## Changing the on-release composition (SRP hook)

Edit `src/ActivitySwitcherApp.cpp` → function `wire()` → the `sm_.addOnRelease(...)` block near the bottom.

Each line is independent and receives the frozen selected `Activity`. Comment out a line to drop that reaction; add a line with your own function to extend the composition.

## Troubleshooting

- **"Another instance is already running"** → a previous process is alive. `pgrep -af kde-activity-switcher` and kill if stale.
- **"XGrabKey failed (BadAccess)"** → something else (KDE global shortcut, another grabber) owns `Super+TAB`. Check System Settings → Shortcuts.
- **"XGrabKeyboard failed rc=..."** → another X11 client (TeamViewer, Synergy, a menu popup) has an active grab. Close it or retry.
- **Overlay appears on the wrong monitor** → edit `AppConfig::targetScreenName` in `src/AppConfig.hpp` to match `xrandr --listmonitors` output name, rebuild.
