#include "OverlayPositioner.hpp"

#include <QDebug>
#include <QGuiApplication>
#include <QRect>
#include <QScreen>

OverlayPositioner::OverlayPositioner(QString targetScreenName)
    : targetName_(std::move(targetScreenName)) {}

QPoint OverlayPositioner::centerFor(const QSize& overlaySize) const {
    QScreen* chosen = nullptr;
    for (QScreen* s : QGuiApplication::screens()) {
        if (s->name() == targetName_) { chosen = s; break; }
    }
    if (!chosen) {
        qWarning() << "Target screen" << targetName_ << "not found; using primary";
        chosen = QGuiApplication::primaryScreen();
    }
    const QRect g = chosen->geometry();
    const int x = g.x() + (g.width()  - overlaySize.width())  / 2;
    const int y = g.y() + (g.height() - overlaySize.height()) / 2;
    return QPoint(x, y);
}
