#pragma once
#include "Activity.hpp"

#include <QList>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QScreen;
class QVBoxLayout;
class QFrame;

namespace LayerShellQt { class Window; }

// Icon row + name label, shown as a Wayland layer-shell overlay that takes the keyboard while visible.
class PickerOverlay : public QWidget {
    Q_OBJECT
public:
    explicit PickerOverlay(QWidget* parent = nullptr);

    void warmIconCache(const QList<Activity>& items);
    void prepare(const QList<Activity>& items, int selectedIndex);
    void setSelected(int index);
    void showOn(QScreen* screen);

private:
    void clearTiles();
    void initLayerShell();

    QVBoxLayout*          outer_      = nullptr;
    QFrame*               iconHost_   = nullptr;
    QHBoxLayout*          iconRow_    = nullptr;
    QLabel*               label_      = nullptr;
    LayerShellQt::Window* layerShell_ = nullptr;
    QList<QFrame*>        tiles_;
    QList<Activity>       items_;
    int                   selected_   = 0;
};
