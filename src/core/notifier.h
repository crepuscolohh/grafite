#pragma once
#include <QString>
#include <memory>

namespace grafite {

// Le notifiche del sistema. Le prove ne usano uno finto.
class Notifier {
public:
    virtual ~Notifier() = default;
    virtual quint32 notify(const QString &title, const QString &text, quint32 replaces) = 0;
    virtual void closeNotification(quint32 id) = 0;
};
std::unique_ptr<Notifier> realNotifier();

} // namespace grafite
