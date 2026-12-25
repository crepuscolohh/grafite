#include "core/themes.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

namespace grafite {
namespace {

const char kDefault[] = "grafite";

struct Default {
    const char *key, *color;
};
constexpr Default kColors[] = {
    {"background", "#161616"}, {"sidebar", "#1c1c1c"}, {"surface", "#242424"}, {"raised", "#303030"},
    {"border", "#3a3a3a"},     {"text", "#e8e8e8"},    {"muted", "#a0a0a0"},   {"accent", "#dcdcdc"},
    {"accentText", "#161616"}, {"danger", "#e08a7d"},
};

QString slug(const QString &name) {
    static const QRegularExpression other(QStringLiteral("[^a-z0-9]+"));
    QString s = name.toLower().normalized(QString::NormalizationForm_KD).replace(other, QStringLiteral("-"));
    while (s.startsWith(u'-')) s.remove(0, 1);
    while (s.endsWith(u'-')) s.chop(1);
    return s.isEmpty() ? QStringLiteral("theme") : s.left(48);
}

} // namespace

const QStringList &themeColorKeys() {
    static const QStringList keys = [] {
        QStringList k;
        for (const auto &c : kColors)
            k << QString::fromLatin1(c.key);
        return k;
    }();
    return keys;
}

std::optional<Theme> parseTheme(const QByteArray &json, QString *error) {
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(json, &parse);
    if (!doc.isObject()) {
        if (error)
            *error = parse.errorString();
        return std::nullopt;
    }
    const auto o = doc.object();
    const auto colors = o.value(QLatin1String("colors")).toObject();
    if (o.value(QLatin1String("name")).toString().trimmed().isEmpty() || colors.isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("Themes", "A theme needs a name and colors.");
        return std::nullopt;
    }
    Theme t;
    t.name = o.value(QLatin1String("name")).toString().trimmed().left(60);
    t.author = o.value(QLatin1String("author")).toString().left(60);
    for (const auto &d : kColors) {
        const QColor c(colors.value(QLatin1String(d.key)).toString());
        t.colors.insert(QString::fromLatin1(d.key), c.isValid() ? c : QColor(QLatin1String(d.color)));
    }
    t.radius = std::clamp(o.value(QLatin1String("radius")).toInt(6), 0, 24);
    t.font = o.value(QLatin1String("font")).toString();
    t.fontScale = std::clamp(o.value(QLatin1String("fontScale")).toDouble(1.0), 0.8, 1.5);
    t.background = o.value(QLatin1String("background")).toString();
    t.backgroundOpacity = std::clamp(o.value(QLatin1String("backgroundOpacity")).toDouble(0.15), 0.0, 1.0);
    return t;
}

QByteArray serializeTheme(const Theme &t) {
    QJsonObject colors;
    for (auto it = t.colors.cbegin(); it != t.colors.cend(); ++it)
        colors.insert(it.key(), it.value().name());
    QJsonObject o{{QStringLiteral("name"), t.name},       {QStringLiteral("author"), t.author},
                  {QStringLiteral("colors"), colors},     {QStringLiteral("radius"), t.radius},
                  {QStringLiteral("font"), t.font},       {QStringLiteral("fontScale"), t.fontScale},
                  {QStringLiteral("background"), t.background},
                  {QStringLiteral("backgroundOpacity"), t.backgroundOpacity}};
    return QJsonDocument(o).toJson();
}

double contrast(const QColor &a, const QColor &b) {
    auto luminance = [](const QColor &c) {
        auto channel = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
    };
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

ThemeStore::ThemeStore(QString builtinDir, QString userDir)
    : m_builtinDir(std::move(builtinDir)), m_userDir(std::move(userDir)) {
    reload();
}

void ThemeStore::reload() {
    m_themes.clear();
    for (const bool builtin : {true, false}) {
        for (const auto &f : QDir(builtin ? m_builtinDir : m_userDir).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
            QFile file(f.filePath());
            if (!file.open(QIODevice::ReadOnly))
                continue;
            auto t = parseTheme(file.readAll());
            if (!t)
                continue;
            t->id = f.completeBaseName();
            t->builtin = builtin;
            const bool taken = std::any_of(m_themes.cbegin(), m_themes.cend(), [&](const Theme &o) { return o.id == t->id; });
            if (!taken)
                m_themes << *t;
        }
    }
    std::stable_sort(m_themes.begin(), m_themes.end(), [](const Theme &a, const Theme &b) {
        const bool da = a.id == QLatin1String(kDefault), db = b.id == QLatin1String(kDefault);
        return da != db ? da : a.builtin > b.builtin;
    });
    if (m_themes.isEmpty()) {
        Theme fallback;
        fallback.id = QString::fromLatin1(kDefault);
        fallback.name = QStringLiteral("Grafite");
        fallback.builtin = true;
        for (const auto &c : kColors)
            fallback.colors.insert(QString::fromLatin1(c.key), QColor(QLatin1String(c.color)));
        m_themes << fallback;
    }
}

const Theme &ThemeStore::byId(const QString &id) const {
    for (const auto &t : m_themes)
        if (t.id == id)
            return t;
    return m_themes.first();
}

std::optional<QString> ThemeStore::save(Theme theme) {
    auto taken = [&](const QString &id) {
        return std::any_of(m_themes.cbegin(), m_themes.cend(), [&](const Theme &t) { return t.id == id; });
    };
    const bool overwrite = !theme.id.isEmpty() && taken(theme.id) && !byId(theme.id).builtin;
    if (!overwrite) {
        const QString base = slug(theme.name);
        theme.id = base;
        for (int n = 2; taken(theme.id); ++n)
            theme.id = base + u'-' + QString::number(n);
    }
    QDir().mkpath(m_userDir);
    QSaveFile f(m_userDir + u'/' + theme.id + QStringLiteral(".json"));
    if (!f.open(QIODevice::WriteOnly) || f.write(serializeTheme(theme)) < 0 || !f.commit())
        return std::nullopt;
    reload();
    return theme.id;
}

bool ThemeStore::remove(const QString &id) {
    if (byId(id).id != id || byId(id).builtin || !QFile::remove(m_userDir + u'/' + id + QStringLiteral(".json")))
        return false;
    reload();
    return true;
}

std::optional<QString> ThemeStore::importFile(const QString &path, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024) {
        if (error)
            *error = QCoreApplication::translate("Themes", "The file cannot be read.");
        return std::nullopt;
    }
    auto t = parseTheme(f.readAll(), error);
    if (!t)
        return std::nullopt;
    if (!t->background.isEmpty() && !QFileInfo::exists(t->background))
        t->background.clear(); // un'immagine sul computer di qualcun altro
    return save(*t);
}

bool ThemeStore::exportFile(const QString &id, const QString &path) const {
    Theme t = byId(id);
    t.background.clear();
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(serializeTheme(t)) > 0 && f.commit();
}

} // namespace grafite
