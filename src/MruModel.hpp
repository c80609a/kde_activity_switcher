#pragma once
#include "Activity.hpp"

#include <QList>
#include <QObject>
#include <QString>

// In-memory most-recently-used list of activities; index 0 is the current activity.
class MruModel : public QObject {
    Q_OBJECT
public:
    explicit MruModel(QObject* parent = nullptr);

    void seed(const QList<Activity>& all, const QString& currentId);
    QList<Activity> items() const;
    void promote(const QString& id);
    int indexOf(const QString& id) const;

public slots:
    void onExternalActivityChanged(const QString& id);
    void updateName(const QString& id, const QString& name);
    void updateIcon(const QString& id, const QString& icon);

private:
    QList<Activity> items_;
};
