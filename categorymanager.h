#ifndef CATEGORYMANAGER_H
#define CATEGORYMANAGER_H

#include <QMap>
#include <QString>
#include <QStringList>

class QJsonObject;
class QJsonArray;

class CategoryManager
{
public:
    static CategoryManager &instance();

    // 类别查询
    int count() const;
    QString name(int classId) const;
    int id(const QString &name) const;
    QStringList allNames() const;
    QMap<int, QString> allCategories() const;

    // 类别修改（需先初始化）
    bool addCategory(const QString &name);
    bool removeCategory(int classId);
    bool renameCategory(int classId, const QString &newName);

    // 持久化
    bool load();
    bool save() const;

    // 初始默认类别（classId=0 -> bicycle）
    void ensureDefault();

private:
    CategoryManager() = default;
    QMap<int, QString> m_categories;
    QString m_configPath;
};

#endif // CATEGORYMANAGER_H
