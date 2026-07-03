#include "datasetmanager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

static QStringList imageExtensions = {
    QStringLiteral("*.jpg"),
    QStringLiteral("*.jpeg"),
    QStringLiteral("*.png"),
    QStringLiteral("*.bmp"),
    QStringLiteral("*.webp")
};

DatasetStats DatasetManager::scanDirectory(const QString &dirPath)
{
    DatasetStats stats;
    QDir dir(dirPath);
    if (!dir.exists()) {
        return stats;
    }

    const QFileInfoList files = dir.entryInfoList(imageExtensions, QDir::Files | QDir::Readable, QDir::Name);
    stats.totalImages = files.size();

    for (const QFileInfo &fileInfo : files) {
        const QString labelPath = fileInfo.absolutePath() + QDir::separator()
                                 + fileInfo.completeBaseName() + QStringLiteral(".txt");
        if (QFile::exists(labelPath)) {
            QFile f(labelPath);
            if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                int lineCount = 0;
                QTextStream stream(&f);
                while (!stream.atEnd()) {
                    QString line = stream.readLine().trimmed();
                    if (!line.isEmpty()) {
                        ++lineCount;
                    }
                }
                f.close();
                if (lineCount > 0) {
                    stats.annotatedImages++;
                    stats.totalBoxes += lineCount;
                } else {
                    stats.unannotatedImages++;
                }
            } else {
                stats.unannotatedImages++;
            }
        } else {
            stats.unannotatedImages++;
        }
    }

    return stats;
}

QVector<ImageFileInfo> DatasetManager::scanImages(const QString &dirPath)
{
    QVector<ImageFileInfo> result;
    QDir dir(dirPath);
    if (!dir.exists()) {
        return result;
    }

    const QFileInfoList files = dir.entryInfoList(imageExtensions, QDir::Files | QDir::Readable, QDir::Name);
    result.reserve(files.size());

    for (const QFileInfo &fileInfo : files) {
        ImageFileInfo info;
        info.fileName = fileInfo.fileName();
        info.absolutePath = fileInfo.absoluteFilePath();
        info.fileSize = fileInfo.size();
        info.status = QStringLiteral("未标注");
        info.boxCount = 0;

        const QString labelPath = fileInfo.absolutePath() + QDir::separator()
                                 + fileInfo.completeBaseName() + QStringLiteral(".txt");
        if (QFile::exists(labelPath)) {
            QFile f(labelPath);
            if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                int lineCount = 0;
                QTextStream stream(&f);
                while (!stream.atEnd()) {
                    QString line = stream.readLine().trimmed();
                    if (!line.isEmpty()) {
                        ++lineCount;
                    }
                }
                f.close();
                if (lineCount > 0) {
                    info.status = QStringLiteral("已标注");
                    info.boxCount = lineCount;
                }
            }
        }
        result.append(info);
    }
    return result;
}

bool DatasetManager::importImages(const QString &dirPath, const QStringList &srcPaths)
{
    QDir destDir(dirPath);
    if (!destDir.exists()) {
        return false;
    }

    bool allSuccess = true;
    for (const QString &srcPath : srcPaths) {
        QFileInfo srcInfo(srcPath);
        if (!srcInfo.exists() || !srcInfo.isFile()) {
            allSuccess = false;
            continue;
        }

        QString destPath = destDir.absoluteFilePath(srcInfo.fileName());
        if (QFile::exists(destPath)) {
            // 如重名，自动增加 _imported 后缀避免覆盖
            QString base = srcInfo.completeBaseName();
            QString ext = srcInfo.suffix();
            destPath = destDir.absoluteFilePath(base + QStringLiteral("_imported.") + ext);
        }

        if (QFile::copy(srcPath, destPath)) {
            // 创建同名的 YOLO 空标注文件
            QFileInfo destInfo(destPath);
            QString labelPath = destInfo.absolutePath() + QDir::separator()
                                 + destInfo.completeBaseName() + QStringLiteral(".txt");
            QFile labelFile(labelPath);
            if (labelFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
                labelFile.close();
            } else {
                allSuccess = false;
            }
        } else {
            allSuccess = false;
        }
    }
    return allSuccess;
}

bool DatasetManager::renameImage(const QString &dirPath, const QString &oldName, const QString &newName)
{
    QDir dir(dirPath);
    if (!dir.exists()) return false;

    QFileInfo oldImgInfo(dir.absoluteFilePath(oldName));
    if (!oldImgInfo.exists()) return false;

    // 格式化并保证文件后缀对齐
    QString ext = oldImgInfo.suffix();
    QString finalNewName = newName;
    if (!newName.endsWith(ext, Qt::CaseInsensitive)) {
        if (newName.contains(QLatin1Char('.'))) {
            int idx = newName.lastIndexOf(QLatin1Char('.'));
            finalNewName = newName.left(idx) + QLatin1Char('.') + ext;
        } else {
            finalNewName = newName + QLatin1Char('.') + ext;
        }
    }

    QString oldImgPath = oldImgInfo.absoluteFilePath();
    QString newImgPath = dir.absoluteFilePath(finalNewName);

    if (QFile::exists(newImgPath)) {
        return false; // 重名冲突
    }

    if (!QFile::rename(oldImgPath, newImgPath)) {
        return false;
    }

    // 同步重命名对应的标签文件
    QString oldLabelPath = oldImgInfo.absolutePath() + QDir::separator() + oldImgInfo.completeBaseName() + QStringLiteral(".txt");
    QFileInfo newImgFileInfo(newImgPath);
    QString newLabelPath = newImgFileInfo.absolutePath() + QDir::separator() + newImgFileInfo.completeBaseName() + QStringLiteral(".txt");

    if (QFile::exists(oldLabelPath)) {
        QFile::rename(oldLabelPath, newLabelPath);
    }

    return true;
}

bool DatasetManager::deleteImage(const QString &dirPath, const QString &fileName)
{
    QDir dir(dirPath);
    if (!dir.exists()) return false;

    QFileInfo imgInfo(dir.absoluteFilePath(fileName));
    if (!imgInfo.exists()) return false;

    QString imgPath = imgInfo.absoluteFilePath();
    QString labelPath = imgInfo.absolutePath() + QDir::separator() + imgInfo.completeBaseName() + QStringLiteral(".txt");

    bool imgDeleted = QFile::remove(imgPath);
    if (QFile::exists(labelPath)) {
        QFile::remove(labelPath);
    }

    return imgDeleted;
}
