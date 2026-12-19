#include "PickerOverlay.hpp"
#include "AppConfig.hpp"

#include <QDebug>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QVBoxLayout>
#include <QWindow>

#include <LayerShellQt/Window>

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
    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);

    outer_ = new QVBoxLayout(this);
    outer_->setContentsMargins(AppConfig::padding, AppConfig::padding,
                               AppConfig::padding, AppConfig::padding);
    outer_->setSpacing(AppConfig::padding / 2);

    // Style rules are scoped by object name, because a bare `QFrame` rule also hits every tile and icon QLabel.
    iconHost_ = new QFrame(this);
    iconHost_->setObjectName(QStringLiteral("iconHost"));
    iconHost_->setStyleSheet(
        "QFrame#iconHost { background-color: rgba(30,30,30,220); border-radius: 8px; }");
    iconRow_ = new QHBoxLayout(iconHost_);
    iconRow_->setContentsMargins(AppConfig::padding, AppConfig::padding,
                                 AppConfig::padding, AppConfig::padding);
    iconRow_->setSpacing(AppConfig::iconGap);
    outer_->addWidget(iconHost_);

    label_ = new QLabel(this);
    label_->setAlignment(Qt::AlignCenter);
    label_->setStyleSheet("QLabel { color: white; background: transparent; font-size: 14px; }");
    outer_->addWidget(label_);

    initLayerShell();
}

// A layer-shell surface on the overlay layer is visible on every virtual desktop and activity, and the
// compositor centres it on its output; exclusive keyboard lets HotkeyController see the Super release.
void PickerOverlay::initLayerShell() {
    winId();
    layerShell_ = LayerShellQt::Window::get(windowHandle());
    if (!layerShell_) {
        qWarning() << "LayerShellQt unavailable (not a Wayland session?)";
        return;
    }
    layerShell_->setScope(QStringLiteral("kde-activity-switcher"));
    layerShell_->setLayer(LayerShellQt::Window::LayerOverlay);
    layerShell_->setAnchors(LayerShellQt::Window::AnchorNone);
    layerShell_->setExclusiveZone(-1);
    layerShell_->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
    layerShell_->setActivateOnShow(true);
    layerShell_->setWantsToBeOnActiveScreen(false);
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
        tile->setObjectName(QStringLiteral("tile"));
        tile->setFixedSize(AppConfig::iconSize + 2 * AppConfig::borderWidth,
                           AppConfig::iconSize + 2 * AppConfig::borderWidth);
        // The stylesheet border already insets the tile contents, so a layout margin would shift the icon off centre.
        auto* lay = new QVBoxLayout(tile);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setAlignment(Qt::AlignCenter);
        auto* pic = new QLabel(tile);
        pic->setFixedSize(AppConfig::iconSize, AppConfig::iconSize);
        pic->setPixmap(iconFor(a));
        pic->setScaledContents(true);
        lay->addWidget(pic);
        iconRow_->addWidget(tile);
        tiles_.append(tile);
    }
    setSelected(selected_);

    // The icon row shrinks to its tiles, and the label spans the icon row width (TODO.md:67).
    const QSize rowSize = iconHost_->sizeHint();
    iconHost_->setFixedSize(rowSize);
    label_->setFixedWidth(rowSize.width());

    // The layer-shell surface keeps the size of the native window created in the constructor (Qt's default
    // 640 px), so the overlay pins its size and asks the compositor for exactly that size.
    outer_->activate();
    const QSize overlaySize = sizeHint();
    setFixedSize(overlaySize);
    if (layerShell_) layerShell_->setDesiredSize(overlaySize);
}

void PickerOverlay::setSelected(int index) {
    if (index < 0 || index >= tiles_.size()) return;
    selected_ = index;
    for (int i = 0; i < tiles_.size(); ++i) {
        const bool on = (i == index);
        tiles_[i]->setStyleSheet(on
            ? QStringLiteral("QFrame#tile { border: %1px solid #4da6ff; border-radius: 4px; }")
                  .arg(AppConfig::borderWidth)
            : QStringLiteral("QFrame#tile { border: %1px solid transparent; }")
                  .arg(AppConfig::borderWidth));
    }
    if (index >= 0 && index < items_.size()) {
        label_->setText(items_[index].name);
    }
}

void PickerOverlay::showOn(QScreen* screen) {
    if (layerShell_ && screen) layerShell_->setScreen(screen);
    show();
    activateWindow();
}
