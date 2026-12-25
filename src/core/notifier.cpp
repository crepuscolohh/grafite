#include "core/notifier.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>

namespace grafite {
using namespace Qt::StringLiterals;
namespace {

QDBusMessage call(const QString &method, const QVariantList &arguments) {
    const QString service = u"org.freedesktop.Notifications"_s;
    auto message = QDBusMessage::createMethodCall(service, u"/org/freedesktop/Notifications"_s, service, method);
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, 2000); // il sistema risponde in pochi millisecondi, o non risponde affatto
}

class RealNotifier : public Notifier {
    quint32 notify(const QString &title, const QString &text, quint32 replaces) override {
        // Urgente: è l'unico modo per farsi vedere sopra un gioco a schermo intero.
        const QString app = u"io.github.grafite"_s;
        const QDBusReply<uint> reply = call(u"Notify"_s, {u"Grafite"_s, replaces, app, title, text, QStringList(),
                                                          QVariantMap{{u"urgency"_s, QVariant::fromValue(uchar(2))}, {u"desktop-entry"_s, app}, {u"transient"_s, true}}, 20000});
        return reply.isValid() ? reply.value() : 0;
    }
    void closeNotification(quint32 id) override { call(u"CloseNotification"_s, {id}); }
};

} // namespace

std::unique_ptr<Notifier> realNotifier() { return std::make_unique<RealNotifier>(); }

} // namespace grafite
