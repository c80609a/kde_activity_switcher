#pragma once
#include "ActivityService.hpp"
#include "HotkeyController.hpp"
#include "MruModel.hpp"
#include "OverlayPositioner.hpp"
#include "PickerOverlay.hpp"
#include "PickerStateMachine.hpp"

#include <QObject>

class ActivitySwitcherApp : public QObject {
    Q_OBJECT
public:
    explicit ActivitySwitcherApp(QObject* parent = nullptr);
    bool start();  // returns false on unrecoverable startup error

private:
    void wire();

    ActivityService     service_;
    MruModel            mru_;
    PickerStateMachine  sm_;
    PickerOverlay       overlay_;
    OverlayPositioner   positioner_;
    HotkeyController    hotkeys_;
};
