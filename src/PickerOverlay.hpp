#pragma once
#include "ActivityService.hpp"

#include <QList>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QVBoxLayout;
class QFrame;

class PickerOverlay : public QWidget {
    Q_OBJECT
public:
    explicit PickerOverlay(QWidget* parent = nullptr);

    void warmIconCache(const QList<Activity>& items);
    void prepare(const QList<Activity>& items, int selectedIndex);
    void setSelected(int index);
    QSize computedSize() const;

protected:
    void showEvent(QShowEvent* e) override;

private:
    void clearTiles();
    void setAllDesktopsSticky();

    QVBoxLayout*        outer_    = nullptr;
    QFrame*             iconHost_ = nullptr;
    QHBoxLayout*        iconRow_  = nullptr;
    QLabel*             label_    = nullptr;
    QList<QFrame*>      tiles_;
    QList<Activity>     items_;
    int                 selected_ = 0;
    bool                stickySet_= false;
};
