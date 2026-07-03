#include "datasetdialog.h"

#include "datasetmanager.h"

#include <QBoxLayout>
#include <QFileDialog>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QInputDialog>
#include <QFileInfo>
#include <QGridLayout>

DatasetDialog::DatasetDialog(const QString &dirPath, QWidget *parent)
    : QDialog(parent)
    , m_dirPath(dirPath)
{
    setWindowTitle(QStringLiteral("数据集深度管理面版"));
    setMinimumSize(780, 560);
    resize(850, 600);
    setModal(true);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(14);

    // ---- 1. 数据集总体统计卡片 (Grid布局) ----
    auto *statsGroup = new QGroupBox(QStringLiteral("数据集统计概要"), this);
    statsGroup->setStyleSheet(QStringLiteral("QGroupBox { font-weight: bold; color: #1F2937; }"));
    auto *statsLayout = new QGridLayout(statsGroup);
    statsLayout->setContentsMargins(16, 16, 16, 16);
    statsLayout->setSpacing(12);

    m_totalLabel = new QLabel(this);
    m_annotatedLabel = new QLabel(this);
    m_unannotatedLabel = new QLabel(this);
    m_boxesLabel = new QLabel(this);

    // 设置字体样式
    QString labelStyle = QStringLiteral("font-size: 13px; color: #4B5563;");
    m_totalLabel->setStyleSheet(labelStyle);
    m_annotatedLabel->setStyleSheet(labelStyle);
    m_unannotatedLabel->setStyleSheet(labelStyle);
    m_boxesLabel->setStyleSheet(labelStyle);

    statsLayout->addWidget(m_totalLabel, 0, 0);
    statsLayout->addWidget(m_annotatedLabel, 0, 1);
    statsLayout->addWidget(m_unannotatedLabel, 1, 0);
    statsLayout->addWidget(m_boxesLabel, 1, 1);

    // ---- 2. 数据集图片扫描列表 (QTableWidget) ----
    auto *listGroup = new QGroupBox(QStringLiteral("数据集图片明细 (包含 CRUD 管理)"), this);
    listGroup->setStyleSheet(QStringLiteral("QGroupBox { font-weight: bold; color: #1F2937; }"));
    auto *listLayout = new QVBoxLayout(listGroup);
    listLayout->setContentsMargins(12, 16, 12, 12);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("图片名称"), QStringLiteral("标注状态"), 
        QStringLiteral("目标标注框数"), QStringLiteral("文件大小")
    });
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setStyleSheet(R"(
        QTableWidget {
            background: white;
            border: 1px solid #E5E7EB;
            border-radius: 10px;
            padding: 4px;
            font-size: 13px;
        }
        QHeaderView::section {
            background: #F3F4F6;
            color: #374151;
            font-weight: bold;
            padding: 8px;
            border: none;
        }
    )");

    listLayout->addWidget(m_table);

    // ---- 3. 操作按钮区域 ----
    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(10);

    m_importBtn = new QPushButton(QStringLiteral("导入图片..."), this);
    m_renameBtn = new QPushButton(QStringLiteral("重命名..."), this);
    m_deleteBtn = new QPushButton(QStringLiteral("删除图片"), this);
    m_refreshBtn = new QPushButton(QStringLiteral("扫描/刷新"), this);
    m_closeBtn = new QPushButton(QStringLiteral("关闭"), this);

    // 高端样式定制
    m_importBtn->setStyleSheet(R"(
        QPushButton { background: #2563EB; color: white; border: none; border-radius: 8px; padding: 9px 18px; font-weight: 600; font-size: 13px; }
        QPushButton:hover { background: #1D4ED8; }
        QPushButton:pressed { background: #1E40AF; }
    )");
    m_deleteBtn->setStyleSheet(R"(
        QPushButton { background: #EF4444; color: white; border: none; border-radius: 8px; padding: 9px 18px; font-weight: 600; font-size: 13px; }
        QPushButton:hover { background: #DC2626; }
        QPushButton:pressed { background: #991B1B; }
    )");
    QString commonBtnStyle = R"(
        QPushButton { background: #FFFFFF; color: #374151; border: 1px solid #D1D5DB; border-radius: 8px; padding: 8px 18px; font-weight: 600; font-size: 13px; }
        QPushButton:hover { background: #F3F4F6; border-color: #9CA3AF; }
        QPushButton:pressed { background: #E5E7EB; }
    )";
    m_renameBtn->setStyleSheet(commonBtnStyle);
    m_refreshBtn->setStyleSheet(commonBtnStyle);
    m_closeBtn->setStyleSheet(commonBtnStyle);

    buttonLayout->addWidget(m_importBtn);
    buttonLayout->addWidget(m_renameBtn);
    buttonLayout->addWidget(m_deleteBtn);
    buttonLayout->addWidget(m_refreshBtn);
    buttonLayout->addStretch();
    buttonLayout->addWidget(m_closeBtn);

    // 组合主布局
    mainLayout->addWidget(statsGroup);
    mainLayout->addWidget(listGroup, 1);
    mainLayout->addLayout(buttonLayout);

    // 绑定槽函数
    connect(m_importBtn, &QPushButton::clicked, this, &DatasetDialog::onImportImages);
    connect(m_renameBtn, &QPushButton::clicked, this, &DatasetDialog::onRenameImage);
    connect(m_deleteBtn, &QPushButton::clicked, this, &DatasetDialog::onDeleteImage);
    connect(m_refreshBtn, &QPushButton::clicked, this, &DatasetDialog::onRefresh);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    // 样式设置
    setStyleSheet(QStringLiteral("QDialog { background: #F5F7FB; }"));

    // 首次载入扫描
    onRefresh();
}

void DatasetDialog::onRefresh()
{
    // 1. 刷新卡片统计数据
    const DatasetStats stats = DatasetManager::scanDirectory(m_dirPath);
    m_totalLabel->setText(QStringLiteral("总图片数： %1 张").arg(stats.totalImages));
    m_annotatedLabel->setText(QStringLiteral("已标注图片： %1 张").arg(stats.annotatedImages));
    m_unannotatedLabel->setText(QStringLiteral("未标注图片： %1 张").arg(stats.unannotatedImages));
    m_boxesLabel->setText(QStringLiteral("标注框总数： %1 个").arg(stats.totalBoxes));

    // 2. 扫描并填充明细表格
    QVector<ImageFileInfo> images = DatasetManager::scanImages(m_dirPath);
    m_table->setRowCount(0); // 清空
    m_table->setRowCount(images.size());

    for (int i = 0; i < images.size(); ++i) {
        const ImageFileInfo &img = images.at(i);
        
        // 列 0：文件名
        m_table->setItem(i, 0, new QTableWidgetItem(img.fileName));
        
        // 列 1：标注状态 (带颜色高亮)
        auto *statusItem = new QTableWidgetItem(img.status);
        if (img.status == QStringLiteral("已标注")) {
            statusItem->setForeground(QColor("#059669")); // 绿色
            statusItem->setBackground(QColor("#ECFDF5"));
        } else {
            statusItem->setForeground(QColor("#DC2626")); // 红色
            statusItem->setBackground(QColor("#FEF2F2"));
        }
        statusItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 1, statusItem);
        
        // 列 2：标注框数量
        auto *boxItem = new QTableWidgetItem(QString::number(img.boxCount));
        boxItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 2, boxItem);
        
        // 列 3：文件大小
        double sizeInKB = img.fileSize / 1024.0;
        QString sizeStr = sizeInKB > 1024.0 
            ? QStringLiteral("%1 MB").arg(sizeInKB / 1024.0, 0, 'f', 2)
            : QStringLiteral("%1 KB").arg(sizeInKB, 0, 'f', 1);
        auto *sizeItem = new QTableWidgetItem(sizeStr);
        sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(i, 3, sizeItem);
    }

    // 自动调整列宽
    m_table->resizeColumnToContents(1);
    m_table->resizeColumnToContents(2);
    m_table->resizeColumnToContents(3);
}

void DatasetDialog::onImportImages()
{
    QStringList filePaths = QFileDialog::getOpenFileNames(
        this, QStringLiteral("选择要导入的图片"), QString(),
        QStringLiteral("图片文件 (*.jpg *.jpeg *.png *.bmp *.webp);;所有文件 (*)")
    );

    if (filePaths.isEmpty()) return;

    if (DatasetManager::importImages(m_dirPath, filePaths)) {
        QMessageBox::information(this, QStringLiteral("导入成功"), 
                                 QStringLiteral("已成功导入 %1 张图片，并自动为您生成了同名的空 YOLO 标注文件！").arg(filePaths.size()));
        onRefresh();
    } else {
        QMessageBox::warning(this, QStringLiteral("导入失败"), QStringLiteral("部分图片导入失败，请检查文件是否存在或是否有写入权限。"));
        onRefresh();
    }
}

void DatasetDialog::onRenameImage()
{
    int row = m_table->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先从表格中选中一张要重命名的图片！"));
        return;
    }

    QString oldName = m_table->item(row, 0)->text();
    QFileInfo oldFileInfo(oldName);
    QString baseName = oldFileInfo.completeBaseName();
    QString ext = oldFileInfo.suffix();

    bool ok;
    QString newBaseName = QInputDialog::getText(
        this, QStringLiteral("重命名图片与标注对"),
        QStringLiteral("请输入新的文件名称（后缀名 .%1 会自动保留）：").arg(ext),
        QLineEdit::Normal, baseName, &ok
    ).trimmed();

    if (!ok || newBaseName.isEmpty() || newBaseName == baseName) return;

    // 构造新文件名
    QString newName = newBaseName + QLatin1Char('.') + ext;

    if (DatasetManager::renameImage(m_dirPath, oldName, newName)) {
        QMessageBox::information(this, QStringLiteral("重命名成功"), 
                                 QStringLiteral("已成功将图片及其同名 .txt 标注文件对同步重命名为:\n%1").arg(newName));
        onRefresh();
    } else {
        QMessageBox::warning(this, QStringLiteral("重命名失败"), 
                             QStringLiteral("重命名失败！可能是新文件名已存在，或者文件被其他程序占用。"));
    }
}

void DatasetDialog::onDeleteImage()
{
    int row = m_table->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先从表格中选中一张要删除的图片！"));
        return;
    }

    QString fileName = m_table->item(row, 0)->text();

    auto reply = QMessageBox::question(
        this, QStringLiteral("安全确认"),
        QStringLiteral("您确定要从物理磁盘中彻底删除图片：\n【%1】\n以及它对应的 YOLO 标注文件（.txt）吗？此操作无法恢复！").arg(fileName),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No
    );

    if (reply != QMessageBox::Yes) return;

    if (DatasetManager::deleteImage(m_dirPath, fileName)) {
        onRefresh();
    } else {
        QMessageBox::warning(this, QStringLiteral("删除失败"), QStringLiteral("删除图片失败，请检查文件是否被其他进程占用。"));
    }
}
