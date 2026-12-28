#pragma once
#include <QByteArray>
#include <QString>
#include <initializer_list>
#include <optional>
#include <vector>

namespace grafite {

// Una voce del formato testuale KeyValues di Valve: un valore oppure un elenco di figli.
struct VdfNode {
    QString key;
    QString value;
    std::vector<VdfNode> children;
    bool isObject = false;

    // La ricerca ignora le maiuscole: Steam stesso scrive "Valve" e "valve", "apps" e "Apps".
    const VdfNode *child(QStringView name) const;
    const VdfNode *path(std::initializer_list<QStringView> names) const;
    QString text(QStringView name, const QString &fallback = {}) const;
};

// Restituisce la radice (i figli sono le chiavi di primo livello), o niente se il testo è malformato.
std::optional<VdfNode> parseVdf(const QByteArray &data);
std::optional<VdfNode> parseVdfFile(const QString &path);
// Lo stesso albero nel formato binario; i numeri diventano testo.
std::optional<VdfNode> parseBinaryVdf(const QByteArray &data);
std::optional<VdfNode> parseBinaryVdfFile(const QString &path);

} // namespace grafite
