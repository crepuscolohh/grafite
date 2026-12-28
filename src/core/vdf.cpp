#include "core/vdf.h"

#include <QFile>
#include <QtEndian>
#include <cstring>

namespace grafite {
namespace {

constexpr int kMaxDepth = 64;

class Parser {
public:
    explicit Parser(const QByteArray &d) : p(d.constData()), end(p + d.size()) {
        if (d.startsWith("\xEF\xBB\xBF"))
            p += 3;
    }

    bool parseInto(VdfNode &parent, int depth) {
        if (depth > kMaxDepth)
            return false;
        for (;;) {
            skipBlank();
            if (p == end)
                return depth == 0;
            if (*p == '}') {
                ++p;
                return depth > 0;
            }
            VdfNode node;
            if (!token(node.key))
                return false;
            skipBlank();
            if (p == end)
                return false;
            if (*p == '{') {
                ++p;
                node.isObject = true;
                if (!parseInto(node, depth + 1))
                    return false;
            } else if (!token(node.value)) {
                return false;
            }
            parent.children.push_back(std::move(node));
        }
    }

private:
    void skipBlank() {
        while (p < end) {
            if (static_cast<unsigned char>(*p) <= ' ') {
                ++p;
            } else if (*p == '/' && p + 1 < end && p[1] == '/') {
                while (p < end && *p != '\n')
                    ++p;
            } else if (*p == '[') { // condizione di piattaforma, come [$WIN32]
                while (p < end && *p != ']' && *p != '\n')
                    ++p;
                if (p < end)
                    ++p;
            } else {
                return;
            }
        }
    }

    bool token(QString &out) {
        QByteArray raw;
        if (*p == '"') {
            for (++p; p < end && *p != '"'; ++p) {
                if (*p == '\\' && p + 1 < end) {
                    ++p;
                    raw += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p;
                } else {
                    raw += *p;
                }
            }
            if (p == end)
                return false;
            ++p;
        } else {
            while (p < end && static_cast<unsigned char>(*p) > ' ' && !strchr("{}\"", *p))
                raw += *p++;
            if (raw.isEmpty())
                return false;
        }
        out = QString::fromUtf8(raw);
        return true;
    }

    const char *p;
    const char *end;
};

bool readBinary(const char *&p, const char *end, VdfNode &parent, int depth) {
    if (depth > kMaxDepth)
        return false;
    auto text = [&](QString &out) {
        const char *stop = p < end ? static_cast<const char *>(memchr(p, 0, size_t(end - p))) : nullptr;
        if (!stop)
            return false;
        out = QString::fromUtf8(p, stop - p);
        p = stop + 1;
        return true;
    };
    while (p < end) {
        const char type = *p++;
        if (type == 8 || type == 11)
            return true;
        VdfNode node;
        if (!text(node.key))
            return false;
        const qsizetype left = end - p;
        switch (type) {
        case 0:
            node.isObject = true;
            if (!readBinary(p, end, node, depth + 1))
                return false;
            break;
        case 1:
            if (!text(node.value))
                return false;
            break;
        case 2: case 3: case 4: case 6:
            if (left < 4)
                return false;
            node.value = type == 3 ? QString::number(qFromLittleEndian<float>(p)) : QString::number(qFromLittleEndian<qint32>(p));
            p += 4;
            break;
        case 7: case 10:
            if (left < 8)
                return false;
            node.value = type == 7 ? QString::number(qFromLittleEndian<quint64>(p)) : QString::number(qFromLittleEndian<qint64>(p));
            p += 8;
            break;
        default: return false;
        }
        parent.children.push_back(std::move(node));
    }
    return depth == 0; // alcuni file finiscono senza il segno di chiusura
}

} // namespace

const VdfNode *VdfNode::child(QStringView name) const {
    for (const auto &c : children)
        if (name.compare(c.key, Qt::CaseInsensitive) == 0)
            return &c;
    return nullptr;
}

const VdfNode *VdfNode::path(std::initializer_list<QStringView> names) const {
    const VdfNode *node = this;
    for (auto name : names)
        if (!(node = node->child(name)))
            return nullptr;
    return node;
}

QString VdfNode::text(QStringView name, const QString &fallback) const {
    const auto *c = child(name);
    return c && !c->isObject ? c->value : fallback;
}

std::optional<VdfNode> parseVdf(const QByteArray &data) {
    VdfNode root;
    root.isObject = true;
    if (!Parser(data).parseInto(root, 0) || root.children.empty())
        return std::nullopt;
    return root;
}

std::optional<VdfNode> parseVdfFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    return parseVdf(f.readAll());
}

std::optional<VdfNode> parseBinaryVdf(const QByteArray &data) {
    VdfNode root;
    root.isObject = true;
    const char *p = data.constData();
    if (!readBinary(p, p + data.size(), root, 0) || root.children.empty())
        return std::nullopt;
    return root;
}

std::optional<VdfNode> parseBinaryVdfFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    return parseBinaryVdf(f.readAll());
}

} // namespace grafite
