#include "core/vdf.h"

#include <QFile>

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

} // namespace grafite
