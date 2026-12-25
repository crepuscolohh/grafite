#pragma once
#include "core/stores.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <functional>

namespace grafite {

// Accesso, elenco dei giochi e avvio per Epic, GOG e Amazon.
// Le credenziali restano nei file dei tre programmi, dentro la cartella di Grafite: qui non vengono
// né conservate né scritte nei registri.
class StoreClient : public QObject {
    Q_OBJECT
public:
    struct Reply {
        int code = -1;
        bool started = false, timedOut = false;
        QByteArray out;
        QString log;
        bool ok() const { return started && !timedOut && code == 0; }
    };
    struct Account {
        bool signedIn = false;
        bool syncing = false;
        QString name;
        QString problem; // l'ultimo aggiornamento non è riuscito
        qint64 syncedAt = 0;
    };
    using Done = std::function<void(const QString &error)>;

    explicit StoreClient(QString dir, QObject *parent = nullptr);

    QString dir() const { return m_dir; }
    // Per le prove: programmi e indirizzi finti.
    void setTool(Source source, const QString &path) { m_tools[int(source)] = path; }
    void setGogServer(const QString &url) { m_gogServer = url; }

    // Perché questo negozio non può funzionare qui; vuoto se va tutto bene.
    QString obstacle(Source source) const;
    QString toolPath(Source source) const; // la versione giusta o, se non c'è ancora, una precedente
    bool hasTool(Source source) const;
    void fetchTool(Source source, Done done);

    Account account(Source source) const { return m_accounts.value(int(source)); }
    void openSignIn(Source source, std::function<void(const QUrl &page, const QString &error)> done);
    void signIn(Source source, const QString &code, Done done);
    void signOut(Source source, Done done);

    // Elenco dei giochi con versioni e stato di installazione. Falso se è già in corso.
    bool sync(Source source, std::function<void(const QList<Game> &games, const QString &error)> done);
    void plan(const Game &game, bool native, const QString &language, std::function<void(const InstallPlan &)> done);
    void acceptLicences(const Game &game, Done done);
    void art(const Game &game, std::function<void(const QString &cover, const QString &hero)> done);
    // Prepara una copia del gioco con ciò che il negozio pretende per avviarlo. La copia può contenere
    // credenziali temporanee: va avviata e buttata.
    void prepare(const Game &game, std::function<void(const Game &ready, const QString &error)> done);

    QProcess *process(Source source, const QStringList &arguments, QObject *parent) const; // da avviare
    void run(Source source, const QStringList &arguments, int seconds, std::function<void(const Reply &)> done);
    QString explain(Source source, const Reply &reply) const;
    static QString withoutSecrets(QString text);

signals:
    void changed();

private:
    QString wantedTool(Source source) const;
    using Got = std::function<void(const QByteArray &body, int status, const QString &error)>;
    void get(const QUrl &url, const QString &token, Got done);
    void gogToken(std::function<void(const QString &token, const QString &error)> done);
    void gogPage(const QString &token, int page, QList<Game> games, std::function<void(const QList<Game> &, const QString &error)> done);
    void gogVersions(QList<Game> games, std::function<void(const QList<Game> &)> done);
    void withInstalled(Source source, const QList<Game> &games, std::function<void(const QList<Game> &)> done);
    void refresh(Source source);
    QUrl gogUrl(const char *host, const QString &path) const;
    QString config(Source source) const { return m_dir + u'/' + storeInfo(source).key; }

    QString m_dir, m_gogServer;
    QHash<int, QString> m_tools;
    QHash<int, Account> m_accounts;
    QJsonObject m_amazonSignIn; // i dati usa e getta dell'accesso in corso
    QNetworkAccessManager m_net;
};

} // namespace grafite
