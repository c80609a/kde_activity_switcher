#pragma once
#include <QString>

// One KDE activity as the switcher shows it: the D-Bus id, the display name and the icon theme name.
struct Activity {
    QString id;
    QString name;
    QString icon;
};
