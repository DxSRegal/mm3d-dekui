// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <vector>
#include "mm3d/mod_layers.h"

// The "mods" folder beside the application: one folder per mod, each with a "romfs"
// (and/or "romfs_ext") folder, directly or inside a folder named after the title ID.
// Disabled mods are listed by name in mods/disabled.txt. Nothing else is written.
namespace MM3D::Mods {
struct Mod {
    QString name;
    QString romfs;     // empty if the mod has none
    QString romfs_ext; // empty if the mod has none
    bool enabled = true;
    bool Usable() const {
        return !romfs.isEmpty() || !romfs_ext.isEmpty();
    }
};

inline QStringList Disabled(const QString& root) {
    QFile file(root + QStringLiteral("/disabled.txt"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QStringList names;
    const auto lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    for (auto line : lines) {
        line.remove(QChar(0xfeff));
        line = line.trimmed();
        if (!line.isEmpty())
            names.push_back(line);
    }
    return names;
}

// Sorted by name. The first mod in the list wins where two mods replace the same file.
inline std::vector<Mod> Scan(const QString& root) {
    std::vector<Mod> mods;
    const auto disabled = Disabled(root);
    const auto folders = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot,
                                              QDir::Name | QDir::IgnoreCase);
    static const QRegularExpression title_id(QStringLiteral("^[0-9A-Fa-f]{16}$"));
    for (const auto& name : folders) {
        Mod mod;
        mod.name = name;
        mod.enabled = !disabled.contains(name, Qt::CaseInsensitive);
        QDir folder(QDir(root).filePath(name));
        const auto has_content = [](const QDir& dir) {
            return dir.exists(QStringLiteral("romfs")) || dir.exists(QStringLiteral("romfs_ext"));
        };
        if (!has_content(folder)) {
            // Many downloads are packed as <title ID>/romfs.
            const auto inner = folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
            for (const auto& child : inner) {
                const QDir candidate(folder.filePath(child));
                if (title_id.match(child).hasMatch() && has_content(candidate)) {
                    folder = candidate;
                    break;
                }
            }
        }
        if (folder.exists(QStringLiteral("romfs")))
            mod.romfs = folder.filePath(QStringLiteral("romfs")) + QLatin1Char('/');
        if (folder.exists(QStringLiteral("romfs_ext")))
            mod.romfs_ext = folder.filePath(QStringLiteral("romfs_ext")) + QLatin1Char('/');
        mods.push_back(mod);
    }
    return mods;
}

inline bool SetEnabled(const QString& root, const QString& name, bool enabled) {
    auto names = Disabled(root);
    names.removeIf([&](const QString& other) {
        return other.compare(name, Qt::CaseInsensitive) == 0;
    });
    if (!enabled)
        names.push_back(name);
    QSaveFile file(root + QStringLiteral("/disabled.txt"));
    if (!QDir().mkpath(root) || !file.open(QIODevice::WriteOnly))
        return false;
    for (const auto& line : names)
        file.write(line.toUtf8() + '\n');
    return file.commit();
}

// Lowest priority first, as ModLayers expects.
inline std::vector<ModLayers::Layer> Layers(const QString& root) {
    std::vector<ModLayers::Layer> layers;
    const auto mods = Scan(root);
    for (auto mod = mods.rbegin(); mod != mods.rend(); ++mod)
        if (mod->enabled && mod->Usable())
            layers.push_back({mod->romfs.toStdString(), mod->romfs_ext.toStdString()});
    return layers;
}
} // namespace MM3D::Mods
