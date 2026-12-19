#include "ActivitySwitcherApp.hpp"
#include "AppConfig.hpp"

#include <QDebug>

ActivitySwitcherApp::ActivitySwitcherApp(QObject* parent)
    : QObject(parent),
      positioner_(QString::fromLatin1(AppConfig::targetScreenName)) {}

bool ActivitySwitcherApp::start() {
    if (!service_.waitUntilAvailable(AppConfig::dbusWaitMs)) {
        qCritical() << "DBus org.kde.ActivityManager not available after" << AppConfig::dbusWaitMs << "ms";
        return false;
    }
    if (!hotkeys_.installGrabs()) return false;
    wire();
    return true;
}

// Composition root: every connection and reaction of the switcher is declared here.
void ActivitySwitcherApp::wire() {
    // MRU seed: current activity first, the rest in kactivitymanagerd order.
    mru_.seed(service_.listRunning(), service_.currentId());
    overlay_.warmIconCache(mru_.items());

    // ActivityService reports only external switches (krunner, pager, other shortcuts).
    // An activity created after startup is unknown to the MRU, so the MRU is re-seeded with it in front.
    connect(&service_, &ActivityService::currentActivityChanged, this, [this](const QString& id) {
        if (mru_.indexOf(id) < 0) {
            mru_.seed(service_.listRunning(), id);
            return;
        }
        mru_.onExternalActivityChanged(id);
    });
    connect(&service_, &ActivityService::activityNameChanged, &mru_, &MruModel::updateName);
    connect(&service_, &ActivityService::activityIconChanged, &mru_, &MruModel::updateIcon);

    // The overlay window receives the keyboard while shown, so HotkeyController watches it for the Super release.
    hotkeys_.watchKeyboardSurface(&overlay_);

    connect(&hotkeys_, &HotkeyController::chordPressed, this, [this] {
        sm_.beginChord(mru_.items());
        sm_.handleChordPressed();
    });
    connect(&hotkeys_, &HotkeyController::tabPressedAgain, &sm_, &PickerStateMachine::handleTabPressedAgain);
    connect(&hotkeys_, &HotkeyController::tabReleased,     &sm_, &PickerStateMachine::handleTabReleased);
    connect(&hotkeys_, &HotkeyController::allReleased,     &sm_, &PickerStateMachine::handleAllReleased);

    sm_.addOnShow([this](int idx, const QList<Activity>& items) {
        overlay_.prepare(items, idx);
        overlay_.showOn(positioner_.targetScreen());
    });

    sm_.addOnSelectionChanged([this](int idx, const Activity&) { overlay_.setSelected(idx); });

    // on_release reactions — edit this block to change what happens when Super is released.
    // Each line is independent and receives the selected Activity frozen at chord start.
    sm_.addOnRelease([this](const Activity&)     { overlay_.hide(); });
    sm_.addOnRelease([this](const Activity& sel) { mru_.promote(sel.id); });
    sm_.addOnRelease([this](const Activity& sel) { service_.setCurrent(sel.id); });
}
