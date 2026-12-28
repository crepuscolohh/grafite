#include "ui/themecontroller.h"

#include <QApplication>
#include <QColorDialog>
#include <QFileDialog>
#include <QFontDatabase>

namespace grafite {
namespace {

QString colorLabel(const QString &key) {
    static const QMap<QString, const char *> labels{
        {QStringLiteral("background"), QT_TRANSLATE_NOOP("ThemeController", "Background")},
        {QStringLiteral("sidebar"), QT_TRANSLATE_NOOP("ThemeController", "Sidebar")},
        {QStringLiteral("surface"), QT_TRANSLATE_NOOP("ThemeController", "Panels")},
        {QStringLiteral("raised"), QT_TRANSLATE_NOOP("ThemeController", "Buttons")},
        {QStringLiteral("border"), QT_TRANSLATE_NOOP("ThemeController", "Borders")},
        {QStringLiteral("text"), QT_TRANSLATE_NOOP("ThemeController", "Text")},
        {QStringLiteral("muted"), QT_TRANSLATE_NOOP("ThemeController", "Secondary text")},
        {QStringLiteral("accent"), QT_TRANSLATE_NOOP("ThemeController", "Main button")},
        {QStringLiteral("accentText"), QT_TRANSLATE_NOOP("ThemeController", "Main button text")},
        {QStringLiteral("danger"), QT_TRANSLATE_NOOP("ThemeController", "Warnings")},
    };
    return QCoreApplication::translate("ThemeController", labels.value(key));
}

} // namespace

ThemeController::ThemeController(QString builtinDir, QString userDir, QObject *parent)
    : QObject(parent), m_store(std::move(builtinDir), std::move(userDir)) {
    m_active = m_shown = m_store.all().first();
    m_currentId = m_active.id;
}

void ThemeController::refresh() {
    m_shown = m_editing || !m_recolor ? m_active : m_recolor(m_active);
    emit changed();
}

void ThemeController::applyFont() {
    if (!qApp)
        return;
    static const QFont system = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    QFont f = system;
    if (!m_active.font.isEmpty())
        f.setFamily(m_active.font);
    QGuiApplication::setFont(f);
}

QVariantList ThemeController::palette() const {
    QVariantList out;
    for (const auto &key : themeColorKeys())
        out << QVariantMap{{QStringLiteral("key"), key}, {QStringLiteral("label"), colorLabel(key)},
                           {QStringLiteral("color"), m_active.colors[key].name()}};
    return out;
}

QString ThemeController::shownName(const Theme &theme) {
    return theme.builtin ? QCoreApplication::translate("Theme", theme.name.toUtf8().constData()) : theme.name;
}

QStringList ThemeController::warnings() const {
    QStringList out;
    auto check = [&](const char *front, const char *back) {
        const QString f = QString::fromLatin1(front), b = QString::fromLatin1(back);
        if (contrast(m_active.colors[f], m_active.colors[b]) < 4.5)
            out << tr("“%1” is hard to read on “%2”.").arg(colorLabel(f), colorLabel(b));
    };
    check("text", "background");
    check("text", "surface");
    check("text", "raised");
    check("muted", "background");
    check("accentText", "accent");
    return out;
}

QVariantList ThemeController::themes() const {
    QVariantList out;
    for (const auto &t : m_store.all()) {
        QVariantMap colors;
        for (auto it = t.colors.cbegin(); it != t.colors.cend(); ++it)
            colors.insert(it.key(), it.value().name());
        out << QVariantMap{{QStringLiteral("id"), t.id}, {QStringLiteral("name"), shownName(t)}, {QStringLiteral("builtin"), t.builtin},
                           {QStringLiteral("radius"), t.radius}, {QStringLiteral("colors"), colors}};
    }
    return out;
}

void ThemeController::select(const QString &id) {
    wear(id);
    emit selected(m_currentId);
}

void ThemeController::wear(const QString &id) {
    m_editing = false;
    m_active = m_store.byId(id);
    m_currentId = m_active.id;
    applyFont();
    refresh();
}

void ThemeController::edit() {
    m_editing = true;
    refresh();
}

void ThemeController::setColor(const QString &key, const QString &color) {
    const QColor c(color.startsWith(u'#') ? color : u'#' + color);
    if (!m_editing || !c.isValid() || !m_active.colors.contains(key) || m_active.colors[key] == c)
        return;
    m_active.colors[key] = c;
    refresh();
}

void ThemeController::set(const QString &property, const QVariant &value) {
    if (!m_editing)
        return;
    if (property == u"radius") m_active.radius = std::clamp(value.toInt(), 0, 24);
    else if (property == u"fontScale") m_active.fontScale = std::clamp(value.toDouble(), 0.8, 1.5);
    else if (property == u"font") m_active.font = value.toString();
    else if (property == u"picture") m_active.background = value.toString();
    else if (property == u"pictureOpacity") m_active.backgroundOpacity = std::clamp(value.toDouble(), 0.0, 1.0);
    if (property == u"font")
        applyFont();
    refresh();
}

bool ThemeController::saveEdit(const QString &name) {
    if (name.trimmed().isEmpty())
        return false;
    Theme t = m_active;
    t.name = name.trimmed();
    const auto id = m_store.save(t);
    if (!id) {
        emit message(tr("The theme could not be saved."));
        return false;
    }
    emit themesChanged();
    select(*id);
    return true;
}

void ThemeController::cancelEdit() { select(m_currentId); }

void ThemeController::remove(const QString &id) {
    if (!m_store.remove(id))
        return;
    emit themesChanged();
    if (id == m_currentId)
        select({});
}

void ThemeController::pickColor(const QString &key) {
    const QColor c = QColorDialog::getColor(m_active.colors.value(key), nullptr, colorLabel(key));
    if (c.isValid())
        setColor(key, c.name());
}

void ThemeController::pickPicture() {
    const QString path = QFileDialog::getOpenFileName(nullptr, tr("Choose a picture"), {},
                                                      tr("Pictures") + QStringLiteral(" (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (!path.isEmpty())
        set(QStringLiteral("picture"), path);
}

void ThemeController::importTheme() {
    const QString path = QFileDialog::getOpenFileName(nullptr, tr("Import a theme"), {}, tr("Themes") + QStringLiteral(" (*.json)"));
    if (path.isEmpty())
        return;
    QString error;
    const auto id = m_store.importFile(path, &error);
    if (!id) {
        emit message(tr("This file is not a theme: %1").arg(error));
        return;
    }
    emit themesChanged();
    select(*id);
}

void ThemeController::exportTheme(const QString &id) {
    const QString path = QFileDialog::getSaveFileName(nullptr, tr("Export the theme"), id + QStringLiteral(".json"),
                                                      tr("Themes") + QStringLiteral(" (*.json)"));
    if (!path.isEmpty())
        emit message(m_store.exportFile(id, path) ? tr("Theme exported.") : tr("The theme could not be exported."));
}

} // namespace grafite
