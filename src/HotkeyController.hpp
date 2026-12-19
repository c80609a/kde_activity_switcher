#pragma once
#include <QObject>
#include <QTimer>

class QAction;
class QWidget;

// Turns Super+Tab into the four chord events of PickerStateMachine on Wayland.
// KGlobalAccel (KWin) reports Tab presses and releases; the focused overlay reports the Super release.
class HotkeyController : public QObject {
    Q_OBJECT
public:
    explicit HotkeyController(QObject* parent = nullptr);

    bool installGrabs();
    void watchKeyboardSurface(QWidget* surface);

signals:
    void chordPressed();
    void tabPressedAgain();
    void tabReleased();
    void allReleased();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void onShortcutPressed();
    void onShortcutActiveChanged(QAction* action, bool active);
    void checkSuperHeld();
    void finishChord();

    QAction* action_  = nullptr;
    QWidget* surface_ = nullptr;
    QTimer   focusTimeout_;
    QTimer   superPoll_;
    bool     chordActive_ = false;
    bool     tabDown_     = false;
    bool     focused_     = false;
};
