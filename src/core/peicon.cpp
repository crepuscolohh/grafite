#include "core/peicon.h"

#include <QFile>
#include <QtEndian>

namespace grafite {
namespace {

// Letture little-endian con controllo dei limiti: un programma può essere troncato o compresso.
struct Bytes {
    const uchar *data;
    qint64 size;
    bool has(qint64 at, qint64 n) const { return at >= 0 && n >= 0 && at <= size - n; }
    quint16 u16(qint64 at) const { return has(at, 2) ? qFromLittleEndian<quint16>(data + at) : 0; }
    quint32 u32(qint64 at) const { return has(at, 4) ? qFromLittleEndian<quint32>(data + at) : 0; }
};

struct Section {
    quint32 address, size, offset;
};

class Resources {
public:
    explicit Resources(Bytes b) : b(b) {
        const qint64 pe = b.u32(0x3c);
        if (b.u16(0) != 0x5a4d || b.u32(pe) != 0x4550)
            return;
        const int count = b.u16(pe + 6);
        const qint64 optional = pe + 24;
        const qint64 directories = optional + (b.u16(optional) == 0x20b ? 112 : 96);
        for (int i = 0; i < count && i < 96; ++i) {
            const qint64 s = optional + b.u16(pe + 20) + i * 40;
            sections << Section{b.u32(s + 12), qMax(b.u32(s + 8), b.u32(s + 16)), b.u32(s + 20)};
        }
        root = offsetOf(b.u32(directories + 2 * 8));
    }

    // Dati della risorsa tipo/id; con id < 0 prende la prima.
    QByteArray find(quint32 type, qint64 id) const {
        if (root < 0)
            return {};
        const qint64 byId = entry(root, type);
        const qint64 byLanguage = byId < 0 ? -1 : entry(byId, id);
        const qint64 leaf = byLanguage < 0 ? -1 : entry(byLanguage, -1, true);
        if (leaf < 0)
            return {};
        const qint64 at = offsetOf(b.u32(leaf)), size = b.u32(leaf + 4);
        if (at < 0 || size > 32 * 1024 * 1024 || !b.has(at, size))
            return {};
        return QByteArray(reinterpret_cast<const char *>(b.data + at), size);
    }

private:
    qint64 offsetOf(quint32 address) const {
        for (const auto &s : sections)
            if (address && address >= s.address && address - s.address < s.size)
                return qint64(address - s.address) + s.offset;
        return -1;
    }

    qint64 entry(qint64 dir, qint64 id, bool wantLeaf = false) const {
        const int count = b.u16(dir + 12) + b.u16(dir + 14);
        for (int i = 0; i < count && i < 4096; ++i) {
            const qint64 e = dir + 16 + i * 8;
            const quint32 target = b.u32(e + 4);
            const bool isDir = target & 0x80000000u;
            if ((id < 0 || b.u32(e) == quint32(id)) && isDir != wantLeaf)
                return root + (target & 0x7fffffffu);
        }
        return -1;
    }

    Bytes b;
    QList<Section> sections;
    qint64 root = -1;
};

} // namespace

QImage windowsProgramIcon(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const uchar *map = f.map(0, f.size());
    if (!map)
        return {};
    const Resources resources(Bytes{map, f.size()});
    const QByteArray group = resources.find(14, -1); // RT_GROUP_ICON
    const Bytes g{reinterpret_cast<const uchar *>(group.constData()), group.size()};
    qint64 best = -1;
    int bestSide = 0, bestDepth = 0;
    for (int i = 0; i < g.u16(4) && g.has(6 + i * 14, 14); ++i) {
        const qint64 at = 6 + i * 14;
        const int side = g.data[at] ? g.data[at] : 256, depth = g.u16(at + 6);
        if (side > bestSide || (side == bestSide && depth > bestDepth)) {
            best = at;
            bestSide = side;
            bestDepth = depth;
        }
    }
    if (best < 0)
        return {};
    const QByteArray icon = resources.find(3, g.u16(best + 12)); // RT_ICON
    if (icon.isEmpty())
        return {};
    // Avvolge l'immagine in un file .ico, che Qt sa leggere.
    QByteArray ico("\0\0\1\0\1\0", 6);
    ico += group.mid(best, 8);
    quint32 numbers[2]{qToLittleEndian(quint32(icon.size())), qToLittleEndian(quint32(22))};
    ico += QByteArray(reinterpret_cast<const char *>(numbers), 8) + icon;
    return QImage::fromData(ico, "ICO");
}

} // namespace grafite
