#include "OverlayPositioner.hpp"

#include <QDebug>
#include <QGuiApplication>
#include <QScreen>

OverlayPositioner::OverlayPositioner(QString targetScreenName)
    : targetName_(std::move(targetScreenName)) {}

QScreen* OverlayPositioner::targetScreen() const {
    for (QScreen* s : QGuiApplication::screens()) {
        if (s->name() == targetName_) return s;
    }
    qWarning() << "Target screen" << targetName_ << "not found; using primary";
    return QGuiApplication::primaryScreen();
}
