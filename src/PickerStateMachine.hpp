#pragma once
#include "Activity.hpp"

#include <QList>
#include <QObject>

#include <functional>
#include <vector>

// Three-state picker: Idle, BothPressed (Super+Tab held) and SuperOnly (Tab released, Super held).
// Reactions are registered once in ActivitySwitcherApp::wire() and run in registration order.
class PickerStateMachine : public QObject {
    Q_OBJECT
public:
    enum class State { Idle, BothPressed, SuperOnly };
    Q_ENUM(State)

    using ShowFn      = std::function<void(int selectedIndex, const QList<Activity>& items)>;
    using SelectionFn = std::function<void(int selectedIndex, const Activity& selected)>;
    using ReleaseFn   = std::function<void(const Activity& selected)>;

    explicit PickerStateMachine(QObject* parent = nullptr);

    // Freezes the activity list for one chord, so external MRU changes do not move the selection.
    void beginChord(const QList<Activity>& items);

    void addOnShow(ShowFn fn);
    void addOnSelectionChanged(SelectionFn fn);
    void addOnRelease(ReleaseFn fn);

    int currentSelectedIndex() const;
    int itemCount() const;
    State currentState() const;

public slots:
    void handleChordPressed();
    void handleTabPressedAgain();
    void handleTabReleased();
    void handleAllReleased();

private:
    State state_ = State::Idle;
    QList<Activity> snapshot_;
    int selected_ = 0;

    std::vector<ShowFn>      onShow_;
    std::vector<SelectionFn> onSelectionChanged_;
    std::vector<ReleaseFn>   onRelease_;
};
