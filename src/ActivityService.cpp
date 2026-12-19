#include "ActivityService.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDebug>
#include <QDeadlineTimer>
#include <QThread>

namespace {
    const QString kService   = QStringLiteral("org.kde.ActivityManager");
    const QString kPath      = QStringLiteral("/ActivityManager/Activities");
    const QString kInterface = QStringLiteral("org.kde.ActivityManager.Activities");

    // kactivitymanagerd reports state 2 for a running activity.
    constexpr int kStateRunning = 2;

    QDBusMessage call(const QString& method, const QVariantList& args = {}) {
        QDBusMessage msg = QDBusMessage::createMethodCall(kService, kPath, kInterface, method);
        msg.setArguments(args);
        return QDBusConnection::sessionBus().call(msg);
    }
}

ActivityService::ActivityService(QObject* parent) : QObject(parent) {
    auto bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kInterface, QStringLiteral("CurrentActivityChanged"),
                this, SLOT(onDBusCurrentActivityChanged(QString)));
    bus.connect(kService, kPath, kInterface, QStringLiteral("ActivityNameChanged"),
                this, SIGNAL(activityNameChanged(QString,QString)));
    bus.connect(kService, kPath, kInterface, QStringLiteral("ActivityIconChanged"),
                this, SIGNAL(activityIconChanged(QString,QString)));
}

// The function polls the session bus until kactivitymanagerd registers, which can lag behind autostart at login.
bool ActivityService::waitUntilAvailable(int timeoutMs) {
    QDeadlineTimer deadline(timeoutMs);
    auto* bus = QDBusConnection::sessionBus().interface();
    while (!deadline.hasExpired()) {
        if (bus && bus->isServiceRegistered(kService)) return true;
        QThread::msleep(200);
    }
    return false;
}

// The function returns running activities in kactivitymanagerd order; Plasma 6 dropped ListActivities(int state),
// so it filters the (id, name, description, icon, state) records of ListActivitiesWithInformation.
QList<Activity> ActivityService::listRunning() {
    QList<Activity> out;
    const QDBusMessage reply = call(QStringLiteral("ListActivitiesWithInformation"));
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        qWarning() << "ListActivitiesWithInformation failed:" << reply.errorMessage();
        return out;
    }
    const QDBusArgument arg = reply.arguments().at(0).value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        QString id, name, description, icon;
        int state = 0;
        arg.beginStructure();
        arg >> id >> name >> description >> icon >> state;
        arg.endStructure();
        if (state == kStateRunning) out.append({id, name, icon});
    }
    arg.endArray();
    return out;
}

QString ActivityService::currentId() {
    QDBusReply<QString> reply = call(QStringLiteral("CurrentActivity"));
    return reply.isValid() ? reply.value() : QString();
}

// The function asks kactivitymanagerd to switch and remembers the id, so the echoed D-Bus signal is not
// reported as an external change.
void ActivityService::setCurrent(const QString& id) {
    if (id.isEmpty() || id == currentId()) return;
    pendingOwnChange_ = id;
    QDBusMessage msg = QDBusMessage::createMethodCall(kService, kPath, kInterface,
                                                      QStringLiteral("SetCurrentActivity"));
    msg.setArguments({id});
    QDBusConnection::sessionBus().asyncCall(msg);
}

void ActivityService::onDBusCurrentActivityChanged(const QString& id) {
    if (!pendingOwnChange_.isEmpty() && id == pendingOwnChange_) {
        pendingOwnChange_.clear();
        return;
    }
    emit currentActivityChanged(id);
}
