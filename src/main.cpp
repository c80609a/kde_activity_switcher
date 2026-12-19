#include "ActivityService.hpp"
#include "ActivitySwitcherApp.hpp"
#include "AppConfig.hpp"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QGuiApplication>
#include <QLockFile>
#include <QScreen>
#include <QStandardPaths>
#include <QStringList>

#include <cstdio>

static int listScreens() {
    for (QScreen* s : QGuiApplication::screens()) {
        const QRect g = s->geometry();
        std::printf("%s %dx%d at (%d,%d)\n",
                    s->name().toUtf8().constData(),
                    g.width(), g.height(), g.x(), g.y());
    }
    return 0;
}

static int probeActivities() {
    ActivityService svc;
    if (!svc.waitUntilAvailable(AppConfig::dbusWaitMs)) {
        std::fprintf(stderr, "DBus org.kde.ActivityManager unavailable\n");
        return 1;
    }
    auto items = svc.listRunning();
    std::printf("running: %d\n", int(items.size()));
    for (const auto& a : items) {
        std::printf("  %s  %s  [%s]\n",
                    a.id.toUtf8().constData(),
                    a.name.toUtf8().constData(),
                    a.icon.toUtf8().constData());
    }
    std::printf("current: %s\n", svc.currentId().toUtf8().constData());
    return 0;
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    // KGlobalAccel files the Super+Tab shortcut under this component name in System Settings → Shortcuts.
    app.setApplicationName(QStringLiteral("kde-activity-switcher"));
    app.setApplicationDisplayName(QStringLiteral("Activity Switcher"));
    app.setDesktopFileName(QStringLiteral("kde-activity-switcher"));
    app.setQuitOnLastWindowClosed(false);

    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--list-screens"))) return listScreens();
    if (args.contains(QStringLiteral("--probe-activities"))) return probeActivities();

    // Single-instance guard — per-user, not /tmp.
    QString lockDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (lockDir.isEmpty())
        lockDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QDir().mkpath(lockDir);
    QLockFile lock(lockDir + QStringLiteral("/kde-activity-switcher.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(100)) {
        qWarning() << "Another instance is already running; exiting.";
        return 1;
    }

    ActivitySwitcherApp switcher;
    if (!switcher.start()) return 1;

    return app.exec();
}
