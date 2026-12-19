#pragma once
#include <QPoint>
#include <QSize>
#include <QString>

class OverlayPositioner {
public:
    explicit OverlayPositioner(QString targetScreenName);
    QPoint centerFor(const QSize& overlaySize) const;

private:
    QString targetName_;
};
