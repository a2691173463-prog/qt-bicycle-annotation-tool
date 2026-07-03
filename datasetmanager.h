#ifndef DATASETMANAGER_H
#define DATASETMANAGER_H

#include <QString>
#include <QStringList>
#include <QVector>

struct DatasetStats {
    int totalImages = 0;
    int annotatedImages = 0;
    int unannotatedImages = 0;
    int totalBoxes = 0;
};

struct ImageFileInfo {
    QString fileName;
    QString status; // "已标注" / "未标注"
    int boxCount = 0;
    qint64 fileSize = 0;
    QString absolutePath;
};

class DatasetManager
{
public:
    // 扫描数据集统计数据
    static DatasetStats scanDirectory(const QString &dirPath);
    
    // 详细扫描目录下所有图片元数据
    static QVector<ImageFileInfo> scanImages(const QString &dirPath);
    
    // 导入外部图片文件，并自动创建对应的 YOLO 空标签文件 (.txt)
    static bool importImages(const QString &dirPath, const QStringList &srcPaths);
    
    // 重命名图片及其对应的 YOLO 标签文件
    static bool renameImage(const QString &dirPath, const QString &oldName, const QString &newName);
    
    // 从物理磁盘彻底删除图片及其对应的 YOLO 标签文件
    static bool deleteImage(const QString &dirPath, const QString &fileName);
};

#endif // DATASETMANAGER_H
