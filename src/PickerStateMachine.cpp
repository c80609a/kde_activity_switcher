#include "PickerStateMachine.hpp"

#include <QDebug>

#include <exception>

namespace {
    // The function runs every reaction; a reaction that throws is logged and does not stop the next ones.
    template <typename Fn, typename... Args>
    void runAll(const std::vector<Fn>& reactions, const Args&... args) {
        for (const auto& fn : reactions) {
            try {
                fn(args...);
            } catch (const std::exception& e) {
                qCritical() << "reaction threw:" << e.what();
            } catch (...) {
                qCritical() << "reaction threw a non-std exception";
            }
        }
    }
}

PickerStateMachine::PickerStateMachine(QObject* parent) : QObject(parent) {}

void PickerStateMachine::beginChord(const QList<Activity>& items) {
    if (state_ != State::Idle) return;
    snapshot_ = items;
}

void PickerStateMachine::addOnShow(ShowFn fn)                 { onShow_.push_back(std::move(fn)); }
void PickerStateMachine::addOnSelectionChanged(SelectionFn fn) { onSelectionChanged_.push_back(std::move(fn)); }
void PickerStateMachine::addOnRelease(ReleaseFn fn)           { onRelease_.push_back(std::move(fn)); }

int PickerStateMachine::currentSelectedIndex() const { return selected_; }
int PickerStateMachine::itemCount() const { return int(snapshot_.size()); }
PickerStateMachine::State PickerStateMachine::currentState() const { return state_; }

// Index 0 is the current activity, so the picker pre-selects the second one when it exists.
void PickerStateMachine::handleChordPressed() {
    if (state_ != State::Idle) { qDebug() << "chordPressed ignored in state" << state_; return; }
    state_ = State::BothPressed;
    selected_ = snapshot_.size() >= 2 ? 1 : 0;
    runAll(onShow_, selected_, snapshot_);
}

// Each new Tab press while Super is held moves the selection one step right, wrapping at the end.
void PickerStateMachine::handleTabPressedAgain() {
    if (state_ != State::SuperOnly) { qDebug() << "tabPressedAgain ignored in state" << state_; return; }
    state_ = State::BothPressed;
    if (snapshot_.isEmpty()) return;
    selected_ = (selected_ + 1) % int(snapshot_.size());
    runAll(onSelectionChanged_, selected_, snapshot_[selected_]);
}

void PickerStateMachine::handleTabReleased() {
    if (state_ != State::BothPressed) { qDebug() << "tabReleased ignored in state" << state_; return; }
    state_ = State::SuperOnly;
}

void PickerStateMachine::handleAllReleased() {
    if (state_ == State::Idle) { qDebug() << "allReleased ignored in state" << state_; return; }
    state_ = State::Idle;
    if (selected_ < 0 || selected_ >= snapshot_.size()) return;
    const Activity selected = snapshot_[selected_];
    runAll(onRelease_, selected);
}
