#include "PickerStateMachine.hpp"

#include <QtTest/QtTest>
#include <stdexcept>

class TestPickerStateMachine : public QObject {
    Q_OBJECT

    QList<Activity> five() {
        return { {"a","A",""},{"b","B",""},{"c","C",""},{"d","D",""},{"e","E",""} };
    }

private slots:
    void chordBeginsAtSecond() {
        PickerStateMachine sm;
        int shownIdx = -1;
        sm.addOnShow([&](int i, const QList<Activity>&){ shownIdx = i; });
        sm.beginChord(five());
        sm.handleChordPressed();
        QCOMPARE(sm.currentState(), PickerStateMachine::State::BothPressed);
        QCOMPARE(shownIdx, 1);
        QCOMPARE(sm.currentSelectedIndex(), 1);
    }
    void tabReleaseEntersSuperOnly() {
        PickerStateMachine sm;
        sm.beginChord(five()); sm.handleChordPressed();
        sm.handleTabReleased();
        QCOMPARE(sm.currentState(), PickerStateMachine::State::SuperOnly);
        QCOMPARE(sm.currentSelectedIndex(), 1);
    }
    void tabPressedAgainAdvances() {
        PickerStateMachine sm;
        int selIdx = -1;
        sm.addOnSelectionChanged([&](int i, const Activity&){ selIdx = i; });
        sm.beginChord(five()); sm.handleChordPressed(); sm.handleTabReleased();
        sm.handleTabPressedAgain();
        QCOMPARE(sm.currentState(), PickerStateMachine::State::BothPressed);
        QCOMPARE(selIdx, 2);
    }
    void wrapAtEnd() {
        PickerStateMachine sm;
        sm.beginChord(five()); sm.handleChordPressed();
        // selected=1. Wrap through: tildeReleased + tildePressedAgain * 4 → 2,3,4,0
        sm.handleTabReleased();
        for (int i = 0; i < 4; ++i) { sm.handleTabPressedAgain(); sm.handleTabReleased(); }
        QCOMPARE(sm.currentSelectedIndex(), 0);
    }
    void allReleasedFiresOnRelease() {
        PickerStateMachine sm;
        QString got;
        sm.addOnRelease([&](const Activity& a){ got = a.id; });
        sm.beginChord(five()); sm.handleChordPressed();
        sm.handleAllReleased();
        QCOMPARE(sm.currentState(), PickerStateMachine::State::Idle);
        QCOMPARE(got, QString("b"));  // index 1
    }
    void staleEventsIgnored() {
        PickerStateMachine sm;
        int shown = 0;
        sm.addOnShow([&](int, const QList<Activity>&){ ++shown; });
        sm.handleTabPressedAgain();  // stale in Idle
        QCOMPARE(shown, 0);
        QCOMPARE(sm.currentState(), PickerStateMachine::State::Idle);
    }
    void exceptionInReactionDoesNotStopOthers() {
        PickerStateMachine sm;
        int ran = 0;
        sm.addOnRelease([](const Activity&){ throw std::runtime_error("boom"); });
        sm.addOnRelease([&](const Activity&){ ++ran; });
        sm.beginChord(five()); sm.handleChordPressed();
        sm.handleAllReleased();
        QCOMPARE(ran, 1);
    }
    void singleItemSelectsZero() {
        PickerStateMachine sm;
        sm.beginChord({ {"a","A",""} });
        sm.handleChordPressed();
        QCOMPARE(sm.currentSelectedIndex(), 0);
    }
};

QTEST_MAIN(TestPickerStateMachine)
#include "test_PickerStateMachine.moc"
