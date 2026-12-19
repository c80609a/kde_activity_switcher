#include "MruModel.hpp"

#include <QtTest/QtTest>

class TestMruModel : public QObject {
    Q_OBJECT
private slots:
    void seedPlacesCurrentFirst() {
        MruModel m;
        QList<Activity> all{ {"a","A",""},{"b","B",""},{"c","C",""},{"d","D",""},{"e","E",""} };
        m.seed(all, "c");
        auto items = m.items();
        QCOMPARE(items.size(), 5);
        QCOMPARE(items[0].id, QString("c"));
        QCOMPARE(items[1].id, QString("a"));
        QCOMPARE(items[2].id, QString("b"));
        QCOMPARE(items[3].id, QString("d"));
        QCOMPARE(items[4].id, QString("e"));
    }
    void promoteMovesToFront() {
        MruModel m;
        QList<Activity> all{ {"a","A",""},{"b","B",""},{"c","C",""},{"d","D",""} };
        m.seed(all, "c");  // [c,a,b,d]
        m.promote("d");
        QCOMPARE(m.items()[0].id, QString("d"));
        QCOMPARE(m.items()[1].id, QString("c"));
    }
    void promoteFrontIsNoop() {
        MruModel m;
        QList<Activity> all{ {"a","A",""},{"b","B",""} };
        m.seed(all, "a");
        m.promote("a");
        QCOMPARE(m.items()[0].id, QString("a"));
        QCOMPARE(m.items()[1].id, QString("b"));
    }
    void indexOfReturnsNegativeForMissing() {
        MruModel m;
        m.seed({{"a","A",""}}, "a");
        QCOMPARE(m.indexOf("missing"), -1);
        QCOMPARE(m.indexOf("a"), 0);
    }
    void updateIconAndNameKeepOrder() {
        MruModel m;
        m.seed({{"a","A","old"},{"b","B",""}}, "b");  // [b,a]
        m.updateIcon("a", "new-icon");
        m.updateName("a", "Renamed");
        QCOMPARE(m.items()[1].icon, QString("new-icon"));
        QCOMPARE(m.items()[1].name, QString("Renamed"));
        QCOMPARE(m.items()[0].id, QString("b"));
    }
};

QTEST_MAIN(TestMruModel)
#include "test_MruModel.moc"
