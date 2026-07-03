#include "categorymanager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

CategoryManager &CategoryManager::instance()
{
    static CategoryManager inst;
    return inst;
}

int CategoryManager::count() const
{
    return m_categories.size();
}

QString CategoryManager::name(int classId) const
{
    return m_categories.value(classId, QStringLiteral("unknown"));
}

int CategoryManager::id(const QString &name) const
{
    for (auto it = m_categories.constBegin(); it != m_categories.constEnd(); ++it) {
        if (it.value() == name) {
            return it.key();
        }
    }
    return -1;
}

QStringList CategoryManager::allNames() const
{
    return m_categories.values();
}

QMap<int, QString> CategoryManager::allCategories() const
{
    return m_categories;
}

bool CategoryManager::addCategory(const QString &name)
{
    if (name.isEmpty()) {
        return false;
    }
    if (id(name) >= 0) {
        return false; // already exists
    }
    int newId = 0;
    if (!m_categories.isEmpty()) {
        newId = (m_categories.lastKey() + 1);
    }
    m_categories[newId] = name;
    save();
    return true;
}

bool CategoryManager::removeCategory(int classId)
{
    if (!m_categories.contains(classId)) {
        return false;
    }
    if (classId == 0) {
        return false; // cannot remove default bicycle
    }
    m_categories.remove(classId);
    save();
    return true;
}

bool CategoryManager::renameCategory(int classId, const QString &newName)
{
    if (!m_categories.contains(classId)) {
        return false;
    }
    if (newName.isEmpty()) {
        return false;
    }
    m_categories[classId] = newName;
    save();
    return true;
}

bool CategoryManager::load()
{
    const QString configDir = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config"));
    QDir().mkpath(configDir);
    m_configPath = QDir(configDir).filePath(QStringLiteral("categories.json"));

    QFile file(m_configPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) {
        return false;
    }

    m_categories.clear();
    const QJsonArray arr = doc.array();
    for (const QJsonValue &val : arr) {
        if (!val.isObject()) continue;
        const QJsonObject obj = val.toObject();
        const int id = obj.value(QStringLiteral("id")).toInt(-1);
        const QString name = obj.value(QStringLiteral("name")).toString();
        if (id >= 0 && !name.isEmpty()) {
            m_categories[id] = name;
        }
    }
    return true;
}

bool CategoryManager::save() const
{
    const QString configDir = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config"));
    QDir().mkpath(configDir);
    const QString path = QDir(configDir).filePath(QStringLiteral("categories.json"));

    QJsonArray arr;
    for (auto it = m_categories.constBegin(); it != m_categories.constEnd(); ++it) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), it.key());
        obj.insert(QStringLiteral("name"), it.value());
        arr.append(obj);
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    return true;
}

void CategoryManager::ensureDefault()
{
    if (m_categories.isEmpty()) {
        m_categories[0] = QStringLiteral("bicycle");
        save();
    }
}
