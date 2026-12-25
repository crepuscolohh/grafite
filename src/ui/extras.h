#pragma once
#include "core/arrivals.h"
#include "core/notifier.h"
#include "core/suggest.h"
#include "core/transfer.h"
#include "ui/controller.h"

namespace grafite {

// Gli aiuti attorno alle partite: consigli, diagnosi, comandi rapidi, pause, giochi appena scaricati, trasloco.
// In QML si chiama Extras.
class Extras : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool transferring READ transferring NOTIFY transferChanged)
    Q_PROPERTY(QVariantMap package READ package NOTIFY transferChanged)    // la libreria aperta, da confermare
public:
    explicit Extras(Controller &app, QObject *parent = nullptr);
    ~Extras() override;

    void start();
    void setNotifier(std::unique_ptr<Notifier> notifier) { m_notifier = std::move(notifier); } // per le prove
    void lookAtTheClock(qint64 now); // promemoria per le pause
    Arrivals &arrivals() { return m_arrivals; }

    // Cosa gioco?
    Q_INVOKABLE QVariantMap suggest(int minutes, int turn);

    // Comandi rapidi: i giochi che corrispondono, dal più probabile.
    Q_INVOKABLE QVariantList find(const QString &text) const;
    Q_INVOKABLE bool wordsMatch(const QString &text, const QString &search) const;

    // Perché non parte?
    Q_INVOKABLE QVariantList diagnose(const QString &id);
    Q_INVOKABLE bool applyFix(const QString &id, int fix, const QString &value); // vero = si può riprovare subito

    // Trasloco
    bool transferring() const { return m_transferring; }
    QVariantMap package() const;
    Q_INVOKABLE void openLibrary();
    Q_INVOKABLE void importLibrary();
    Q_INVOKABLE void forgetLibrary();
    void openFrom(const QString &file);
    transfer::Places places() const;

signals:
    void transferChanged();
    void arrived(const QVariantList &candidates);
    void themeChosen(const QString &id); // dopo un trasloco

private:
    void watchDownloads();
    void onArrived(const QList<Candidate> &found);

    Controller &m_app;
    Database &m_db;
    std::unique_ptr<Notifier> m_notifier = realNotifier();
    Arrivals m_arrivals;
    QTimer m_tick;
    struct Pause {
        int reminded = 0;
        quint32 notification = 0;
    };
    QHash<QString, Pause> m_pauses;
    transfer::Package m_package;
    QString m_watching;
    bool m_transferring = false, m_started = false;
};

} // namespace grafite
