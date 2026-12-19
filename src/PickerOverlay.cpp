#include "PickerOverlay.hpp"
#include "AppConfig.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QVBoxLayout>
#include <QX11Info>

#include <X11/Xatom.h>
#include <X11/Xlib.h>

namespace {
QPixmap fallbackPixmap(const Activity& a) {
    QPixmap pm(AppConfig::iconSize, AppConfig::iconSize);
    // Hash color from id for variety.
    uint h = qHash(a.id);
    pm.fill(QColor::fromHsv(int(h % 360), 160, 180));
    QPainter p(&pm);
    p.setPen(Qt::white);
    QFont f = p.font();
    f.setPointSize(20);
    f.setBold(true);
    p.setFont(f);
    const QString letter = a.name.isEmpty() ? QStringLiteral("?") : a.name.left(1).toUpper();
    p.drawText(pm.rect(), Qt::AlignCenter, letter);
    return pm;
}

QPixmap iconFor(const Activity& a) {
    if (!a.icon.isEmpty()) {
        QIcon icon = QIcon::fromTheme(a.icon);
        if (!icon.isNull()) {
            QPixmap pm = icon.pixmap(AppConfig::iconSize, AppConfig::iconSize);
            if (!pm.isNull()) return pm;
        }
    }
    return fallbackPixmap(a);
}
}  // namespace

PickerOverlay::PickerOverlay(QWidget* parent) : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool
                   | Qt::WindowStaysOnTopHint
                   | Qt::X11BypassWindowManagerHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);

    outer_ = new QVBoxLayout(this);
    outer_->setContentsMargins(AppConfig::padding, AppConfig::padding,
                               AppConfig::padding, AppConfig::padding);
    outer_->setSpacing(AppConfig::padding / 2);

    iconHost_ = new QFrame(this);
    iconHost_->setStyleSheet(
        "QFrame { background-color: rgba(30,30,30,220); border-radius: 8px; }");
    iconRow_ = new QHBoxLayout(iconHost_);
    iconRow_->setContentsMargins(AppConfig::padding, AppConfig::padding,
                                 AppConfig::padding, AppConfig::padding);
    iconRow_->setSpacing(AppConfig::iconGap);
    outer_->addWidget(iconHost_);

    label_ = new QLabel(this);
    label_->setAlignment(Qt::AlignCenter);
    label_->setStyleSheet("QLabel { color: white; background: transparent; font-size: 14px; }");
    outer_->addWidget(label_);
}

void PickerOverlay::warmIconCache(const QList<Activity>& items) {
    for (const auto& a : items) {
        if (!a.icon.isEmpty()) QIcon::fromTheme(a.icon);
    }
}

void PickerOverlay::clearTiles() {
    for (QFrame* t : tiles_) { iconRow_->removeWidget(t); delete t; }
    tiles_.clear();
}

void PickerOverlay::prepare(const QList<Activity>& items, int selectedIndex) {
    items_ = items;
    selected_ = selectedIndex;
    clearTiles();
    for (const auto& a : items_) {
        auto* tile = new QFrame(iconHost_);
        tile->setFixedSize(AppConfig::iconSize + 2 * AppConfig::borderWidth,
                           AppConfig::iconSize + 2 * AppConfig::borderWidth);
        auto* lay = new QVBoxLayout(tile);
        lay->setContentsMargins(AppConfig::borderWidth, AppConfig::borderWidth,
                                AppConfig::borderWidth, AppConfig::borderWidth);
        auto* pic = new QLabel(tile);
        pic->setFixedSize(AppConfig::iconSize, AppConfig::iconSize);
        pic->setPixmap(iconFor(a));
        pic->setScaledContents(true);
        lay->addWidget(pic);
        iconRow_->addWidget(tile);
        tiles_.append(tile);
    }
    setSelected(selected_);
    outer_->activate();
    iconHost_->adjustSize();
    adjustSize();
    // Label spans the icon row width (TODO.md:67).
    label_->setFixedWidth(iconHost_->width());
}

void PickerOverlay::setSelected(int index) {
    if (index < 0 || index >= tiles_.size()) return;
    selected_ = index;
    for (int i = 0; i < tiles_.size(); ++i) {
        const bool on = (i == index);
        tiles_[i]->setStyleSheet(on
            ? QStringLiteral("QFrame { border: %1px solid #4da6ff; border-radius: 4px; }")
                  .arg(AppConfig::borderWidth)
            : QStringLiteral("QFrame { border: %1px solid transparent; }")
                  .arg(AppConfig::borderWidth));
    }
    if (index >= 0 && index < items_.size()) {
        label_->setText(items_[index].name);
    }
}

QSize PickerOverlay::computedSize() const { return sizeHint(); }

void PickerOverlay::setAllDesktopsSticky() {
    if (stickySet_) return;
    Display* d = QX11Info::display();
    if (!d) return;
    Atom desktopAtom = XInternAtom(d, "_NET_WM_DESKTOP", False);
    long value = 0xFFFFFFFFL;  // sentinel: all desktops
    XChangeProperty(d, winId(), desktopAtom, XA_CARDINAL, 32,
                    PropModeReplace, reinterpret_cast<unsigned char*>(&value), 1);
    stickySet_ = true;
}

void PickerOverlay::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    setAllDesktopsSticky();
}
