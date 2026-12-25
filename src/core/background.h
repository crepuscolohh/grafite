#pragma once
#include <QCoreApplication>
#include <QPointer>
#include <QThreadPool>

namespace grafite {

// Fa un lavoro lento fuori dal thread dell'interfaccia e ne riporta lì il risultato, se `owner` esiste ancora.
template <typename Work, typename Done>
void inBackground(QObject *owner, Work work, Done done) {
    QThreadPool::globalInstance()->start([owner = QPointer<QObject>(owner), work = std::move(work), done = std::move(done)]() mutable {
        QMetaObject::invokeMethod(qApp, [owner, result = work(), done] {
            if (owner)
                done(result);
        }, Qt::QueuedConnection);
    });
}

} // namespace grafite
