#pragma once
#include <QString>

class QScreen;

// Picks the monitor for the overlay by output name; the layer-shell compositor centres the overlay on it.
class OverlayPositioner {
public:
    explicit OverlayPositioner(QString targetScreenName);
    QScreen* targetScreen() const;

private:
    QString targetName_;
};
