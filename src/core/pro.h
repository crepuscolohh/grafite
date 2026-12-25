#pragma once
#include "core/game.h"

#include <QJsonArray>
#include <QObject>
#include <QVariantMap>
#include <memory>

class QQmlEngine;

namespace grafite {

class Application;

// Grafite Pro visto dall'interfaccia: c'è in questa copia, è attivo. In QML si chiama Pro.
class ProStatus : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool included READ included CONSTANT)
    Q_PROPERTY(bool active READ active NOTIFY changed)
public:
    using QObject::QObject;
    virtual bool included() const { return false; }
    virtual bool active() const { return false; }
signals:
    void changed();
};

// Dove Grafite Pro si aggancia al resto. Il suo codice non è in questo repository: senza, vale quello che c'è qui,
// cioè niente, e Grafite funziona lo stesso.
class ProModule {
public:
    virtual ~ProModule() = default;
    virtual ProStatus &status() { return m_none; }
    virtual void registerTypes(QQmlEngine &) {}
    virtual void start() {}
    virtual QString obstacle(const Game &) const { return {}; } // perché adesso questo gioco non si può avviare
    virtual void addSettings(QVariantMap &) const {}            // le sue preferenze, accanto alle altre
    // Le raccolte con delle regole. Senza Pro restano conservate, ma non si mostrano.
    virtual QJsonObject cleanRules(const QJsonObject &rules) const { return rules.value(QLatin1String("rules")).toArray().isEmpty() ? QJsonObject() : rules; }
    virtual bool obeys(const Game &, const QJsonObject &) const { return false; }

private:
    ProStatus m_none;
};

std::unique_ptr<ProModule> makePro(Application &app);

} // namespace grafite
