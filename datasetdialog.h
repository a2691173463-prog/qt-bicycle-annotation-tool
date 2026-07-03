#ifndef DATASETDIALOG_H
#define DATASETDIALOG_H

#include <QDialog>
#include <QVector>

class QLabel;
class QPushButton;
class QTableWidget;

class DatasetDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DatasetDialog(const QString &dirPath, QWidget *parent = nullptr);

private slots:
    void onRefresh();
    void onImportImages();
    void onRenameImage();
    void onDeleteImage();

private:
    QString m_dirPath;
    
    // 统计文本标签
    QLabel *m_totalLabel = nullptr;
    QLabel *m_annotatedLabel = nullptr;
    QLabel *m_unannotatedLabel = nullptr;
    QLabel *m_boxesLabel = nullptr;
    
    // 图片扫描表格
    QTableWidget *m_table = nullptr;
    
    // 操作按钮组
    QPushButton *m_importBtn = nullptr;
    QPushButton *m_renameBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
};

#endif // DATASETDIALOG_H
