#include "HotkeyController.hpp"
#include "AppConfig.hpp"

#include <KGlobalAccel>

#include <QAction>
#include <QDebug>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLoggingCategory>
#include <QWidget>

// Chord traces stay off unless QT_LOGGING_RULES="kas.hotkey.debug=true" is set.
Q_LOGGING_CATEGORY(lcHotkey, "kas.hotkey", QtInfoMsg)

namespace {
    const QKeySequence kChord(Qt::META | Qt::Key_Tab);

    bool isSuperKey(int key) {
        return key == Qt::Key_Meta || key == Qt::Key_Super_L || key == Qt::Key_Super_R;
    }
}

HotkeyController::HotkeyController(QObject* parent) : QObject(parent) {
    action_ = new QAction(this);
    action_->setObjectName(QStringLiteral("walk-activities-mru"));
    action_->setText(QStringLiteral("Walk through activities (MRU picker)"));

    focusTimeout_.setSingleShot(true);
    focusTimeout_.setInterval(AppConfig::focusTimeoutMs);
    superPoll_.setInterval(AppConfig::superPollMs);

    connect(action_, &QAction::triggered, this, &HotkeyController::onShortcutPressed);
    connect(KGlobalAccel::self(), &KGlobalAccel::globalShortcutActiveChanged,
            this, &HotkeyController::onShortcutActiveChanged);
    // Without keyboard focus the overlay cannot see Super being released, so the chord commits as a quick tap.
    connect(&focusTimeout_, &QTimer::timeout, this, [this] {
        qWarning() << "Overlay got no keyboard focus in" << AppConfig::focusTimeoutMs << "ms; committing chord";
        finishChord();
    });
    connect(&superPoll_, &QTimer::timeout, this, &HotkeyController::checkSuperHeld);
}

// The function registers Super+Tab with KGlobalAccel and returns false if another component already owns it.
bool HotkeyController::installGrabs() {
    KGlobalAccel::self()->setGlobalShortcut(action_, kChord);
    if (!KGlobalAccel::self()->shortcut(action_).contains(kChord)) {
        qCritical() << "Super+Tab is taken by another global shortcut (Plasma's \"Walk through activities\"?)."
                    << "Clear it in System Settings → Shortcuts.";
        return false;
    }
    return true;
}

void HotkeyController::watchKeyboardSurface(QWidget* surface) {
    surface_ = surface;
    surface_->installEventFilter(this);
}

// KWin sends a new press for every Tab tap; a press while Tab is still down is ignored as a repeat.
void HotkeyController::onShortcutPressed() {
    if (!chordActive_) {
        chordActive_ = true;
        tabDown_ = true;
        focused_ = false;
        qCDebug(lcHotkey) << "chordPressed";
        focusTimeout_.start();
        emit chordPressed();
        return;
    }
    if (tabDown_) return;
    tabDown_ = true;
    qCDebug(lcHotkey) << "tabPressedAgain";
    emit tabPressedAgain();
}

void HotkeyController::onShortcutActiveChanged(QAction* action, bool active) {
    if (action != action_ || active || !chordActive_ || !tabDown_) return;
    tabDown_ = false;
    qCDebug(lcHotkey) << "tabReleased";
    emit tabReleased();
}

bool HotkeyController::eventFilter(QObject* watched, QEvent* event) {
    if (watched != surface_ || !chordActive_) return QObject::eventFilter(watched, event);

    switch (event->type()) {
    case QEvent::WindowActivate:
    case QEvent::FocusIn:
        // Wayland sends the held modifiers right after keyboard focus enters, so the check runs on the next loop pass.
        if (!focused_) {
            focused_ = true;
            focusTimeout_.stop();
            superPoll_.start();
            QTimer::singleShot(0, this, &HotkeyController::checkSuperHeld);
        }
        break;
    case QEvent::KeyRelease:
        if (isSuperKey(static_cast<QKeyEvent*>(event)->key())) finishChord();
        return true;
    case QEvent::WindowDeactivate:
        // Another surface took the keyboard, so the Super release can no longer be seen.
        if (focused_) finishChord();
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

void HotkeyController::checkSuperHeld() {
    if (!chordActive_ || !focused_) return;
    if (!(QGuiApplication::queryKeyboardModifiers() & Qt::MetaModifier)) finishChord();
}

void HotkeyController::finishChord() {
    if (!chordActive_) return;
    chordActive_ = false;
    tabDown_ = false;
    focused_ = false;
    focusTimeout_.stop();
    superPoll_.stop();
    qCDebug(lcHotkey) << "allReleased";
    emit allReleased();
}
