#include "core/protons.h"

#include "core/storage.h"
#include "core/transfer.h"

#include <QCollator>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <algorithm>

namespace grafite {
using namespace Qt::StringLiterals;

QList<OwnRunner> ownRunners(const QString &dir) {
    QList<OwnRunner> out;
    for (const auto &d : QDir(dir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (QFileInfo::exists(d.filePath() + u"/proton"_s))
            out << OwnRunner{d.fileName(), d.canonicalFilePath(), folderBytes(d.filePath())};
    QCollator order;
    order.setNumericMode(true);
    std::sort(out.begin(), out.end(), [&](const OwnRunner &a, const OwnRunner &b) { return order.compare(a.name, b.name) > 0; });
    return out;
}

QString adoptRunner(const QString &archive, const QByteArray &wanted, const QString &dir, const QString &name) {
    struct Then {
        QString file;
        ~Then() { QFile::remove(file); }
    } then{archive};
    QFile f(archive);
    if (!f.open(QIODevice::ReadOnly))
        return f.errorString();
    QCryptographicHash hash(wanted.size() == 128 ? QCryptographicHash::Sha512 : QCryptographicHash::Sha256);
    if (!hash.addData(&f) || wanted.isEmpty() || hash.result().toHex() != wanted.toLower())
        return u"checksum"_s;
    f.close();
    QTemporaryDir tmp(dir + u"/.nuovo-XXXXXX"_s); // sullo stesso disco, così poi basta rinominare
    if (!tmp.isValid())
        return tmp.errorString();
    if (const QString error = transfer::tar({u"-xzf"_s, archive, u"--force-local"_s, u"--no-same-owner"_s, u"-C"_s, tmp.path()}); !error.isEmpty())
        return error;
    for (const auto &d : QDir(tmp.path()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!QFileInfo::exists(d.filePath() + u"/proton"_s))
            continue;
        const QString target = dir + u'/' + name;
        QDir(target).removeRecursively();
        return QDir().rename(d.filePath(), target) ? QString() : u"rename"_s;
    }
    return u"proton"_s; // non contiene quello che dovrebbe
}

bool removeRunner(const QString &dir, const QString &name) {
    if (name.isEmpty() || name.contains(u'/') || name.startsWith(u'.'))
        return false;
    const QFileInfo target(dir + u'/' + name);
    return !target.isSymLink() && QFileInfo::exists(target.filePath() + u"/proton"_s) && QDir(target.filePath()).removeRecursively();
}

} // namespace grafite
