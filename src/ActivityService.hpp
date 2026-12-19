#pragma once
#include "Activity.hpp"

#include <QList>
#include <QObject>
#include <QString>

// Thin wrapper around org.kde.ActivityManager.Activities on the session bus.
class ActivityService : public QObject {
    Q_OBJECT
public:
    explicit ActivityService(QObject* parent = nullptr);

    bool waitUntilAvailable(int timeoutMs);
    QList<Activity> listRunning();
    QString currentId();
    void setCurrent(const QString& id);

signals:
    // Fires only for activity changes made by someone else (the switcher's own setCurrent is muted).
    void currentActivityChanged(const QString& id);
    // Relayed from kactivitymanagerd when the user renames an activity or picks a new icon in System Settings.
    void activityNameChanged(const QString& id, const QString& name);
    void activityIconChanged(const QString& id, const QString& icon);

private slots:
    void onDBusCurrentActivityChanged(const QString& id);

private:
    QString pendingOwnChange_;
};
