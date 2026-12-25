#include "core/storeclient.h"

#include "core/background.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace grafite {
namespace {

constexpr auto kOwnerOnly = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;

} // namespace

StoreClient::StoreClient(QString dir, QObject *parent) : QObject(parent), m_dir(std::move(dir)) {
    QDir().mkpath(m_dir);
    QFile::setPermissions(m_dir, kOwnerOnly); // dentro ci sono le credenziali
    m_net.setTransferTimeout(30000);
    for (const Source s : kStores)
        refresh(s);
}

void StoreClient::refresh(Source source) {
    auto &a = m_accounts[int(source)];
    a.signedIn = isSignedIn(source, m_dir);
    a.name = a.signedIn ? accountName(source, m_dir) : QString();
    if (!a.signedIn) {
        a.problem.clear();
        a.syncedAt = 0;
    }
    emit changed();
}

// ---------------------------------------------------------------- programmi

QString StoreClient::wantedTool(Source source) const {
    const auto tool = storeTool(source, QSysInfo::currentCpuArchitecture());
    return tool ? m_dir + u"/tools/"_s + tool->name + u'-' + tool->version : QString();
}

QString StoreClient::toolPath(Source source) const {
    if (const QString chosen = m_tools.value(int(source)); !chosen.isEmpty())
        return chosen;
    const QFileInfo wanted(wantedTool(source));
    if (wanted.isExecutable())
        return wanted.filePath();
    // Dopo un aggiornamento di Grafite senza rete, i giochi devono partire lo stesso.
    const auto older = QDir(wanted.path()).entryInfoList({wanted.fileName().section(u'-', 0, 0) + u"-*"_s}, QDir::Files | QDir::Executable, QDir::Time);
    return older.isEmpty() ? wanted.filePath() : older.first().filePath();
}

bool StoreClient::hasTool(Source source) const { return QFileInfo(toolPath(source)).isExecutable(); }

QString StoreClient::obstacle(Source source) const {
    if (m_tools.contains(int(source)))
        return {};
    const auto tool = storeTool(source, QSysInfo::currentCpuArchitecture());
    if (!tool)
        return tr("Not available for this processor.");
    if (tool->python && QStandardPaths::findExecutable(u"python3"_s).isEmpty())
        return tr("Python 3 is needed. Install the package: %1").arg(u"python3"_s);
    return {};
}

void StoreClient::fetchTool(Source source, Done done) {
    if (const QString why = obstacle(source); !why.isEmpty())
        return done(why);
    if (m_tools.contains(int(source)) || QFileInfo(wantedTool(source)).isExecutable())
        return done({});
    const StoreTool tool = *storeTool(source, QSysInfo::currentCpuArchitecture());
    get(tool.url, {}, [this, source, tool, done = std::move(done)](const QByteArray &body, int, const QString &error) {
        if (!error.isEmpty())
            return done(tr("%1 could not be downloaded: %2").arg(tool.name, error));
        if (QCryptographicHash::hash(body, QCryptographicHash::Sha256).toHex() != tool.sha256)
            return done(tr("The downloaded %1 is not the expected file, so it was thrown away. Try again later.").arg(tool.name));
        const QString path = wantedTool(source);
        QDir dir(QFileInfo(path).absolutePath());
        dir.mkpath(u"."_s);
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(body) != body.size() || !f.setPermissions(kOwnerOnly) || !f.commit())
            return done(tr("%1 could not be saved: %2").arg(tool.name, f.errorString()));
        for (const auto &old : dir.entryList({tool.name + u"-*"_s}, QDir::Files))
            if (old != QFileInfo(path).fileName())
                dir.remove(old);
        emit changed();
        done({});
    });
}

QProcess *StoreClient::process(Source source, const QStringList &arguments, QObject *parent) const {
    auto *p = new QProcess(parent);
    auto env = QProcessEnvironment::systemEnvironment();
    QDir().mkpath(config(source));
    // Ognuno con la sua cartella: Heroic o altri programmi già presenti non vengono toccati.
    env.insert(source == Source::Epic ? u"LEGENDARY_CONFIG_PATH"_s : source == Source::Gog ? u"GOGDL_CONFIG_PATH"_s : u"NILE_CONFIG_PATH"_s,
               config(source));
    env.insert(u"PYTHONUNBUFFERED"_s, u"1"_s);
    env.insert(u"PYTHONDONTWRITEBYTECODE"_s, u"1"_s);
    p->setProcessEnvironment(env);
    p->setProgram(toolPath(source));
    p->setArguments(source == Source::Gog ? QStringList{u"--auth-config-path"_s, config(source) + u"/auth.json"_s} + arguments : arguments);
    p->setStandardInputFile(QProcess::nullDevice()); // se chiede qualcosa deve fallire, non aspettare per sempre
    return p;
}

void StoreClient::run(Source source, const QStringList &arguments, int seconds, std::function<void(const Reply &)> done) {
    auto *p = process(source, arguments, this);
    auto *limit = new QTimer(p);
    limit->setSingleShot(true);
    connect(limit, &QTimer::timeout, p, [p] {
        p->setProperty("late", true);
        p->kill();
    });
    connect(p, &QProcess::finished, this, [p, done](int code, QProcess::ExitStatus status) {
        p->deleteLater();
        done({status == QProcess::NormalExit ? code : -1, true, p->property("late").toBool(), p->readAllStandardOutput(),
              QString::fromUtf8(p->readAllStandardError())});
    });
    connect(p, &QProcess::errorOccurred, this, [p, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return; // gli altri errori arrivano anche con finished
        p->deleteLater();
        done({-1, false, false, {}, p->errorString()});
    });
    limit->start(seconds * 1000);
    p->start();
}

QString StoreClient::withoutSecrets(QString text) {
    static const QRegularExpression query(uR"re((https?://[^\s?'"]+)\?[^\s'"]*)re"_s), token(uR"re([\w.~+/=-]{40,})re"_s);
    return text.replace(query, u"\\1"_s).replace(token, u"…"_s);
}

QString StoreClient::explain(Source source, const Reply &r) const {
    const QString store = storeInfo(source).name;
    if (!r.started)
        return tr("%1 could not be started: %2").arg(toolPath(source), r.log);
    if (r.timedOut)
        return tr("%1 took too long to answer. Try again.").arg(store);
    static const QRegularExpression expired(u"No saved credentials|Login failed|not logged in|InvalidCredentials|invalid_grant"_s,
                                            QRegularExpression::CaseInsensitiveOption),
        offline(u"ConnectionError|NameResolution|Max retries|Network is unreachable|name resolution|Failed to reach|ConnectTimeout|ReadTimeout"_s,
                QRegularExpression::CaseInsensitiveOption),
        prefix(uR"re(^\s*(\[[\w ]+\]\s*)?(ERROR|CRITICAL|FATAL)(\s*\[\w+\])?:\s*)re"_s);
    // Prima la rete: senza connessione anche una sessione valida sembra scaduta.
    if (r.log.contains(offline))
        return tr("%1 cannot be reached. Check your connection.").arg(store);
    if (r.log.contains(expired))
        return tr("Your %1 session has expired. Sign in again.").arg(store);
    if (r.log.contains(u"Traceback (most recent call last)"_s)) // un guasto del programma: i dettagli servono solo nel registro
        return tr("%1 did not answer as expected.").arg(store);
    QString last;
    for (const auto &line : r.log.split(u'\n', Qt::SkipEmptyParts))
        if (line.contains(prefix) || !line.startsWith(u' '))
            last = line;
    last = withoutSecrets(last).remove(prefix).trimmed().left(300);
    return last.isEmpty() ? tr("%1 did not answer as expected.").arg(store) : tr("%1 answered: %2").arg(store, last);
}

// ---------------------------------------------------------------- rete

void StoreClient::get(const QUrl &url, const QString &token, Got done) {
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Grafite/" GRAFITE_VERSION ""_s);
    if (!token.isEmpty()) {
        request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
        // Senza accesso GOG rimanda alla pagina di ingresso: il token non deve seguire il rimando.
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    }
    auto *reply = m_net.get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        const bool ok = reply->error() == QNetworkReply::NoError;
        done(ok ? reply->readAll() : QByteArray(), reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
             ok ? QString() : withoutSecrets(reply->errorString()));
    });
}

QUrl StoreClient::gogUrl(const char *host, const QString &path) const {
    return QUrl(m_gogServer.isEmpty() ? u"https://"_s + QString::fromLatin1(host) + u".gog.com"_s + path : m_gogServer + path);
}

void StoreClient::gogToken(std::function<void(const QString &, const QString &)> done) {
    run(Source::Gog, {u"auth"_s}, 60, [this, done = std::move(done)](const Reply &r) {
        const QString token = QJsonDocument::fromJson(r.out).object()["access_token"_L1].toString();
        if (!token.isEmpty())
            return done(token, {});
        // Risponde "null" sia senza rete sia con una sessione scaduta: lo si dice com'è.
        done({}, r.ok() && r.log.trimmed().isEmpty()
                     ? tr("GOG did not renew the session. Check your connection; if it happens again, sign out and sign in.")
                     : explain(Source::Gog, r));
    });
}

// ---------------------------------------------------------------- accesso

void StoreClient::openSignIn(Source source, std::function<void(const QUrl &, const QString &)> done) {
    if (source == Source::Epic)
        return done(QUrl(u"https://legendary.gl/epiclogin"_s), {});
    if (source == Source::Gog)
        return done(QUrl(u"https://auth.gog.com/auth?client_id=46899977096215655&redirect_uri=https%3A%2F%2Fembed.gog.com%2Fon_login_"
                         "success%3Forigin%3Dclient&response_type=code&layout=galaxy"_s), {});
    run(source, {u"auth"_s, u"--login"_s, u"--non-interactive"_s}, 60, [this, source, done = std::move(done)](const Reply &r) {
        m_amazonSignIn = QJsonDocument::fromJson(r.out).object();
        const QUrl url(m_amazonSignIn["url"_L1].toString());
        if (url.scheme() == u"https" && (url.host() == u"amazon.com" || url.host().endsWith(u".amazon.com")))
            done(url, {});
        else
            done({}, explain(source, r));
    });
}

void StoreClient::signIn(Source source, const QString &code, Done done) {
    QStringList arguments{u"auth"_s, u"--code"_s, code};
    if (source == Source::Amazon)
        arguments = {u"register"_s, u"--code"_s, code,
                     u"--client-id"_s, m_amazonSignIn["client_id"_L1].toString(),
                     u"--code-verifier"_s, m_amazonSignIn["code_verifier"_L1].toString(),
                     u"--serial"_s, m_amazonSignIn["serial"_L1].toString()};
    run(source, arguments, 120, [this, source, done = std::move(done)](const Reply &r) {
        // I tre programmi escono con 0 anche quando il codice è sbagliato: conta ciò che hanno salvato.
        if (!isSignedIn(source, m_dir)) {
            const bool offline = r.log.contains(u"ConnectionError"_s) || r.log.contains(u"Failed to reach"_s);
            return done(!r.started || r.timedOut || offline ? explain(source, r)
                                                            : tr("%1 did not accept the code. It works only once and for a few minutes: open the "
                                                                 "sign-in page again and copy the new one.").arg(storeInfo(source).name));
        }
        for (const auto &file : QDir(config(source)).entryInfoList(QDir::Files | QDir::Hidden))
            QFile::setPermissions(file.filePath(), QFile::ReadOwner | QFile::WriteOwner);
        if (source != Source::Gog) {
            refresh(source);
            return done({});
        }
        const QString token = QJsonDocument::fromJson(r.out).object()["access_token"_L1].toString();
        get(gogUrl("embed", u"/userData.json"_s), token, [this, done](const QByteArray &body, int, const QString &) {
            QSaveFile f(config(Source::Gog) + u"/account.json"_s);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(QJsonDocument(QJsonObject{{u"username"_s, QJsonDocument::fromJson(body).object()["username"_L1]}}).toJson());
                f.commit();
            }
            refresh(Source::Gog);
            done({});
        });
    });
}

void StoreClient::signOut(Source source, Done done) {
    // Se il negozio non risponde, le credenziali su questo computer vanno tolte lo stesso.
    auto forget = [this, source, done = std::move(done)] {
        const QDir dir(config(source));
        for (const QString &name : {u"user.json"_s, u"auth.json"_s, u"account.json"_s, u"nile/current_user.json"_s, u"nile/library.json"_s, u"nile/syncpoint.raw"_s})
            QFile::remove(dir.filePath(name));
        for (const auto &secret : QDir(dir.filePath(u"nile"_s)).entryInfoList({u"*.enc"_s}, QDir::Files))
            QFile::remove(secret.filePath());
        refresh(source);
        done(account(source).signedIn ? tr("The credentials could not be removed from %1").arg(dir.path()) : QString());
    };
    if (source == Source::Gog || !hasTool(source))
        return forget();
    run(source, {u"auth"_s, source == Source::Epic ? u"--delete"_s : u"--logout"_s}, 40, [forget](const Reply &) { forget(); });
}

// ---------------------------------------------------------------- libreria

void StoreClient::withInstalled(Source source, const QList<Game> &games, std::function<void(const QList<Game> &)> done) {
    inBackground(this, [source, games, dir = m_dir] {
        auto all = games;
        const auto installed = readInstalled(source, dir);
        QSet<QString> listed;
        for (auto &g : all) {
            applyInstalled(g, installed);
            listed << g.sourceId;
        }
        // Un gioco installato resta in libreria anche se il negozio non lo elenca più.
        for (const auto &i : installed) {
            if (listed.contains(i.sourceId))
                continue;
            Game g;
            g.id = storeGameId(source, i.sourceId);
            g.source = source;
            g.sourceId = i.sourceId;
            g.title = i.title;
            applyInstalled(g, installed);
            all << g;
        }
        return all;
    }, std::move(done));
}

bool StoreClient::sync(Source source, std::function<void(const QList<Game> &, const QString &)> done) {
    auto &a = m_accounts[int(source)];
    if (a.syncing || !a.signedIn)
        return false;
    a.syncing = true;
    emit changed();
    auto finish = [this, source, done = std::move(done)](const QList<Game> &games, const QString &error) {
        auto &account = m_accounts[int(source)];
        account.syncing = false;
        account.problem = error;
        if (error.isEmpty())
            account.syncedAt = QDateTime::currentSecsSinceEpoch();
        emit changed();
        done(games, error);
    };

    if (source == Source::Epic) {
        run(source, {u"list"_s, u"--json"_s}, 900, [this, source, finish](const Reply &r) {
            if (!r.ok() || !QJsonDocument::fromJson(r.out).isArray())
                return finish({}, explain(source, r));
            withInstalled(source, parseEpicLibrary(r.out), [finish](const QList<Game> &games) { finish(games, {}); });
        });
    } else if (source == Source::Amazon) {
        run(source, {u"library"_s, u"sync"_s}, 600, [this, source, finish](const Reply &r) {
            QFile f(config(source) + u"/nile/library.json"_s);
            if (!r.ok() || r.log.contains(u"error syncing"_s) || !f.open(QIODevice::ReadOnly))
                return finish({}, explain(source, r));
            withInstalled(source, parseAmazonLibrary(f.readAll()), [this, source, finish](const QList<Game> &games) {
                run(source, {u"list-updates"_s, u"--json"_s}, 120, [games, finish](const Reply &updates) {
                    const auto json = QJsonDocument::fromJson(updates.out);
                    auto all = games;
                    if (updates.ok() && json.isArray())
                        for (auto &g : all)
                            if (!g.version.isEmpty()) // il negozio dice solo quali sono vecchi, non il numero nuovo
                                g.latest = json.array().contains(g.sourceId) ? u"new"_s : g.version;
                    finish(all, {});
                });
            });
        });
    } else {
        gogToken([this, finish](const QString &token, const QString &error) {
            if (!error.isEmpty())
                return finish({}, error);
            gogPage(token, 1, {}, [this, finish](const QList<Game> &games, const QString &error) {
                if (!error.isEmpty())
                    return finish({}, error);
                withInstalled(Source::Gog, games, [this, finish](const QList<Game> &all) {
                    gogVersions(all, [finish](const QList<Game> &ready) { finish(ready, {}); });
                });
            });
        });
    }
    return true;
}

void StoreClient::gogPage(const QString &token, int page, QList<Game> games, std::function<void(const QList<Game> &, const QString &)> done) {
    get(gogUrl("embed", u"/account/getFilteredProducts?mediaType=1&page=%1"_s.arg(page)), token,
        [this, token, page, games, done](const QByteArray &body, int status, const QString &error) {
            if (status == 401 || (status >= 300 && status < 400))
                return done({}, tr("Your %1 session has expired. Sign in again.").arg(u"GOG"_s));
            const GogPage got = parseGogPage(body);
            if (!got.pages)
                return done({}, error.isEmpty() ? tr("%1 did not answer as expected.").arg(u"GOG"_s) : tr("%1 answered: %2").arg(u"GOG"_s, error));
            if (page >= got.pages)
                return done(games + got.games, {});
            gogPage(token, page + 1, games + got.games, done);
        });
}

void StoreClient::gogVersions(QList<Game> games, std::function<void(const QList<Game> &)> done) {
    struct Work {
        QList<Game> games;
        int left = 1;
    };
    auto work = std::make_shared<Work>();
    work->games = std::move(games);
    auto step = [work, done = std::move(done)] {
        if (--work->left == 0)
            done(work->games);
    };
    for (qsizetype i = 0; i < work->games.size(); ++i) {
        const Game &g = work->games[i];
        if (g.version.isEmpty())
            continue;
        ++work->left;
        const bool native = g.kind == Kind::Native;
        const QUrl url = native ? gogUrl("api", u"/products/%1?expand=downloads"_s.arg(g.sourceId))
                                : gogUrl("content-system", u"/products/%1/os/windows/builds?generation=2"_s.arg(g.sourceId));
        get(url, {}, [work, step, i, native](const QByteArray &body, int, const QString &) {
            work->games[i].latest = native ? parseGogLinuxVersion(body) : parseGogBuild(body);
            step();
        });
    }
    step();
}

void StoreClient::art(const Game &game, std::function<void(const QString &, const QString &)> done) {
    if (game.source != Source::Gog)
        return done(game.store["cover"_L1].toString(), game.store["hero"_L1].toString());
    get(gogUrl("gamesdb", u"/platforms/gog/external_releases/"_s + game.sourceId), {}, [done](const QByteArray &body, int, const QString &) {
        const auto [cover, hero] = parseGogArt(body);
        done(cover, hero);
    });
}

// ---------------------------------------------------------------- installazione e avvio

void StoreClient::plan(const Game &game, bool native, const QString &language, std::function<void(const InstallPlan &)> done) {
    const Source source = game.source;
    const QString id = game.sourceId;
    // Un gioco può restare in libreria dopo l'uscita dal negozio: GOG darebbe anche i dettagli, ma non i file.
    if (!account(source).signedIn) {
        InstallPlan p;
        p.error = tr("%1 is not connected. Connect it to install its games.").arg(storeInfo(source).name);
        return done(p);
    }
    auto failed = [this, source, done](const Reply &r) {
        InstallPlan p;
        p.error = explain(source, r);
        done(p);
    };
    if (source == Source::Epic) {
        run(source, {u"info"_s, id, u"--json"_s}, 180, [=, this](const Reply &r) {
            InstallPlan p = parsePlan(source, r.out, {});
            if (!r.ok() || !p.diskBytes)
                return failed(r);
            for (const auto &dlc : game.store["dlcs"_L1].toArray())
                p.dlcs << dlc.toString();
            run(source, {u"eula"_s, id, u"--json"_s}, 120, [p, done](const Reply &e) mutable {
                p.licences = parseLicences(e.out);
                done(p);
            });
        });
    } else if (source == Source::Amazon) {
        run(source, {u"install"_s, id, u"--info"_s, u"--json"_s}, 180, [=](const Reply &r) {
            const InstallPlan p = parsePlan(source, r.out, {});
            r.ok() && p.diskBytes ? done(p) : failed(r);
        });
    } else {
        auto ask = [=, this](const QString &lang, auto &&then) {
            run(source, {u"info"_s, id, u"--platform"_s, native ? u"linux"_s : u"windows"_s, u"--lang"_s, lang, u"--with-dlcs"_s}, 180, then);
        };
        ask(language, [=](const Reply &r) {
            InstallPlan p = parsePlan(source, r.out, language);
            if (!r.ok() || p.version.isEmpty())
                return failed(r);
            p.language = closestLanguage(p.languages, language);
            if (p.language.isEmpty() || p.language == language)
                return done(p);
            // Le dimensioni valgono per la lingua chiesta: se non c'è, si ripete con quella trovata.
            ask(p.language, [=](const Reply &again) {
                InstallPlan q = parsePlan(source, again.out, p.language);
                if (!again.ok() || q.version.isEmpty())
                    return failed(again);
                q.language = p.language;
                done(q);
            });
        });
    }
}

void StoreClient::acceptLicences(const Game &game, Done done) {
    run(game.source, {u"-y"_s, u"eula"_s, game.sourceId}, 120, [this, source = game.source, done = std::move(done)](const Reply &r) {
        done(r.ok() && !r.log.contains(u"Failed to accept"_s) ? QString() : explain(source, r));
    });
}

void StoreClient::prepare(const Game &game, std::function<void(const Game &, const QString &)> done) {
    if (game.source == Source::Gog)
        return done(withStoreArguments(game), {});
    const Source source = game.source;
    if (source == Source::Amazon)
        return run(source, {u"launch"_s, game.sourceId, u"--json"_s, u"--no-wine"_s}, 60, [=, this](const Reply &r) {
            const auto ready = withLaunchReply(source, game, r.out);
            ready ? done(*ready, {}) : done(game, explain(source, r));
        });
    const QStringList arguments{u"launch"_s, game.sourceId, u"--json"_s, u"--no-wine"_s, u"--skip-version-check"_s};
    run(source, arguments, 60, [=, this](const Reply &r) {
        if (const auto ready = withLaunchReply(source, game, r.out))
            return done(*ready, {});
        // Senza rete, o con la sessione scaduta, molti giochi partono lo stesso.
        run(source, arguments + QStringList{u"--offline"_s}, 60, [=, this](const Reply &offline) {
            const auto ready = withLaunchReply(source, game, offline.out);
            ready ? done(*ready, {}) : done(game, explain(source, r));
        });
    });
}

} // namespace grafite
