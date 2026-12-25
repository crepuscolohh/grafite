#include "core/translator.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace grafite {

bool JsonTranslator::loadJson(const QString &path) {
    m_text.clear();
    return add(path);
}

bool JsonTranslator::loadAll(const QString &code, const QStringList &folders) {
    m_text.clear();
    for (const auto &folder : folders)
        add(folder + u'/' + code + QStringLiteral(".json"));
    return !m_text.isEmpty() || (code != u"en" && loadAll(QStringLiteral("en"), folders));
}

bool JsonTranslator::add(const QString &path) {
    const QString code = QFileInfo(path).completeBaseName().section(u'_', 0, 0);
    m_zeroIsOne = code == u"fr" || code == u"pt";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const auto o = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = o.begin(); it != o.end(); ++it) {
        const auto forms = it.value().toObject();
        const QString text = it.value().toString();
        m_text.insert(it.key().toUtf8(), forms.isEmpty() ? Entry{text, text}
                                                         : Entry{forms.value(QLatin1String("one")).toString(),
                                                                 forms.value(QLatin1String("other")).toString()});
    }
    return !m_text.isEmpty();
}

QString JsonTranslator::translate(const char *, const char *source, const char *, int n) const {
    const auto it = m_text.constFind(QByteArray(source));
    if (it == m_text.cend())
        return {};
    return n == 1 || (n == 0 && m_zeroIsOne) ? it->one : it->other;
}

} // namespace grafite
