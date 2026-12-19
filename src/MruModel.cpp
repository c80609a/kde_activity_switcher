#include "MruModel.hpp"

#include <QDebug>

MruModel::MruModel(QObject* parent) : QObject(parent) {}

// The function puts the current activity first and keeps the rest in kactivitymanagerd order (no history at startup).
void MruModel::seed(const QList<Activity>& all, const QString& currentId) {
    items_ = all;
    promote(currentId);
}

QList<Activity> MruModel::items() const { return items_; }

void MruModel::promote(const QString& id) {
    const int i = indexOf(id);
    if (i > 0) items_.move(i, 0);
}

int MruModel::indexOf(const QString& id) const {
    for (int i = 0; i < items_.size(); ++i) {
        if (items_[i].id == id) return i;
    }
    return -1;
}

void MruModel::onExternalActivityChanged(const QString& id) {
    if (indexOf(id) < 0) {
        qWarning() << "MRU: unknown activity" << id << "— ignored";
        return;
    }
    promote(id);
}
