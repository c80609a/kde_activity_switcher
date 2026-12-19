#pragma once

namespace AppConfig {
    // Wayland output name of the middle monitor (X11 called it HDMI-0); see `kscreen-doctor -o`.
    inline constexpr char targetScreenName[] = "HDMI-A-1";

    inline constexpr int iconSize    = 50;
    inline constexpr int iconGap     = 4;
    inline constexpr int borderWidth = 3;
    inline constexpr int padding     = 12;

    // main() and ActivityService wait this long for kactivitymanagerd at login.
    inline constexpr int dbusWaitMs = 10000;

    // HotkeyController commits the chord if the overlay gets no keyboard focus within this time.
    inline constexpr int focusTimeoutMs = 1000;
    // HotkeyController re-checks the Super modifier this often while the overlay is shown.
    inline constexpr int superPollMs = 50;
}
