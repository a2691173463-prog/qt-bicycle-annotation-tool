#include "mainwindow.h"

#include <QAbstractItemView>
#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPair>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QVBoxLayout>


#include "annotationcanvas.h"
#include "annotationdata.h"
#include "annotationviewmodel.h"
#include "trainingdialog.h"
#include "quantizedialog.h"
#include "inferencedialog.h"
#include "statisticsdialog.h"
#include "categorydialog.h"
#include "categorymanager.h"
#include "datasetdialog.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_viewModel(new AnnotationViewModel(this))
{
    setupUi();
    setupActions();
    setupConnections();
    applyWindowStyle();
    updateStatusIndicators();
    updateActionStates();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (confirmNavigateAway(QStringLiteral("关闭程序"))) {
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::openTrainingDialog()
{
    auto *dialog = new TrainingDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void MainWindow::openQuantizeDialog()
{
    auto *dialog = new QuantizeDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QuantizeDialog::quantizeFinished, this, [this, dialog](const QString &modelPath) {
        QMessageBox::information(this, QStringLiteral("量化完成"),
                                 QStringLiteral("量化成功!\n模型路径: %1\n\n是否立即打开推理窗口?").arg(modelPath));
        dialog->deleteLater();
        openInferenceDialog();
    });
    dialog->show();
}

void MainWindow::openInferenceDialog()
{
    auto *dialog = new InferenceDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &InferenceDialog::detectionsReady,
            this, &MainWindow::onDetectionsReady);
    dialog->show();
}

void MainWindow::openStatisticsDialog()
{
    auto *dialog = new StatisticsDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void MainWindow::openCategoryDialog()
{
    auto *dialog = new CategoryDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->exec();
    refreshCategoryComboBox();
}

void MainWindow::openDatasetDialog()
{
    const QString dirPath = m_viewModel->currentDirectory();
    if (dirPath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先打开一个数据集目录！"));
        return;
    }
    
    // 如果当前图片标注有修改，提示保存，避免刷新时丢失标注
    if (!confirmNavigateAway(QStringLiteral("管理数据集"))) {
        return;
    }
    
    // 使用更稳健的栈内存分配运行模态对话框
    DatasetDialog dialog(dirPath, this);
    dialog.exec();
    
    // 重新载入当前数据集目录，同步在管理面板中进行的所有 CRUD 新增、删除或重命名操作
    m_viewModel->openDirectory(dirPath);
}

void MainWindow::onActiveCategoryChanged(int index)
{
    if (index < 0) return;
    const int classId = m_categoryComboBox->itemData(index).toInt();
    m_canvas->setActiveClassId(classId);
}

void MainWindow::refreshCategoryComboBox()
{
    const QSignalBlocker blocker(m_categoryComboBox);
    m_categoryComboBox->clear();
    const auto cats = CategoryManager::instance().allCategories();
    for (auto it = cats.constBegin(); it != cats.constEnd(); ++it) {
        m_categoryComboBox->addItem(it.value(), it.key());
    }
    // select id=0 by default
    const int idx = m_categoryComboBox->findData(0);
    if (idx >= 0) {
        m_categoryComboBox->setCurrentIndex(idx);
    }
    m_canvas->setActiveClassId(0);
}

void MainWindow::onDetectionsReady(const QList<DetectionBox> &detections,
                                   const QString &imagePath,
                                   const QString &modelPath)
{
    Q_UNUSED(modelPath)

    // 加载检测结果图片到画布
    if (!imagePath.isEmpty()) {
        QImage img(imagePath);
        if (!img.isNull()) {
            m_canvas->setImage(img);
            m_canvas->setAnnotations(m_viewModel->currentAnnotations());
        }
    }

    // 叠加显示检测框
    m_canvas->showDetections(detections);
    statusBar()->showMessage(
        QStringLiteral("检测完成: %1 个目标").arg(detections.size()), 5000);
}

void MainWindow::openFolder()
{
    if (!confirmNavigateAway(QStringLiteral("切换目录"))) {
        return;
    }

    const QString dirPath = QFileDialog::getExistingDirectory(this,
                                                              QStringLiteral("选择图片文件夹"),
                                                              m_viewModel->currentDirectory().isEmpty() ? QString() : m_viewModel->currentDirectory());
    if (dirPath.isEmpty()) {
        return;
    }

    m_viewModel->openDirectory(dirPath);
}

void MainWindow::saveCurrent()
{
    QString errorMessage;
    if (!m_viewModel->saveCurrent(&errorMessage)) {
        QMessageBox::critical(this, QStringLiteral("保存失败"), errorMessage);
        return;
    }

    refreshAnnotationList();
    updateStatusIndicators();
    updateActionStates();
}

void MainWindow::onPreviousImage()
{
    if (!confirmNavigateAway(QStringLiteral("切换到上一张图片"))) {
        return;
    }

    m_viewModel->previousImage();
}

void MainWindow::onNextImage()
{
    if (!confirmNavigateAway(QStringLiteral("切换到下一张图片"))) {
        return;
    }

    m_viewModel->nextImage();
}

void MainWindow::onImageSelectionChanged(int row)
{
    if (row < 0 || row == m_viewModel->currentIndex()) {
        return;
    }

    if (!confirmNavigateAway(QStringLiteral("切换图片"))) {
        QSignalBlocker blocker(m_imageListWidget);
        m_imageListWidget->setCurrentRow(m_viewModel->currentIndex());
        return;
    }

    m_viewModel->setCurrentIndex(row);
}

void MainWindow::onAnnotationSelectionChanged(int row)
{
    if (row == m_canvas->selectedIndex()) {
        return;
    }

    m_canvas->selectAnnotation(row);
}

void MainWindow::onCanvasAnnotationsChanged()
{
    m_viewModel->setCurrentAnnotations(m_canvas->annotations());
    refreshAnnotationList();
    updateStatusIndicators();
    updateActionStates();
}

void MainWindow::onCanvasSelectionChanged(int index)
{
    QSignalBlocker blocker(m_annotationListWidget);
    m_annotationListWidget->setCurrentRow(index);
    updateActionStates();
}

void MainWindow::onDeleteSelectedAnnotation()
{
    m_canvas->deleteSelectedAnnotation();
}

void MainWindow::refreshImageList()
{
    QSignalBlocker blocker(m_imageListWidget);
    m_imageListWidget->clear();

    const QStringList imageNames = m_viewModel->imageFileNames();
    for (const QString &name : imageNames) {
        m_imageListWidget->addItem(name);
    }

    m_imageListWidget->setCurrentRow(m_viewModel->currentIndex());
    updateStatusIndicators();
    updateActionStates();
}

void MainWindow::syncCurrentImage()
{
    if (!m_viewModel->hasCurrentImage()) {
        m_canvas->clearImage();
        refreshAnnotationList();
        updateStatusIndicators();
        updateActionStates();
        return;
    }

    {
        QSignalBlocker blocker(m_imageListWidget);
        m_imageListWidget->setCurrentRow(m_viewModel->currentIndex());
    }

    m_canvas->setImage(m_viewModel->currentImage());
    m_canvas->setAnnotations(m_viewModel->currentAnnotations());
    refreshAnnotationList();
    updateStatusIndicators();
    updateActionStates();
}

void MainWindow::updateStatusIndicators()
{
    const QString imageName = m_viewModel->currentImageName().isEmpty()
        ? QStringLiteral("未打开图片")
        : QStringLiteral("当前图片：%1 (%2/%3)")
              .arg(m_viewModel->currentImageName())
              .arg(m_viewModel->currentIndex() + 1)
              .arg(m_viewModel->imageCount());

    const int boxCount = m_viewModel->hasCurrentImage() ? m_canvas->annotations().size() : 0;

    m_imageInfoLabel->setText(imageName);
    m_countInfoLabel->setText(QStringLiteral("标注框：%1").arg(boxCount));
    m_dirtyInfoLabel->setText(m_viewModel->isDirty() ? QStringLiteral("状态：未保存") : QStringLiteral("状态：已保存"));

    const QString baseTitle = QStringLiteral("自行车目标检测标注工具");
    setWindowTitle(m_viewModel->isDirty() ? baseTitle + QStringLiteral(" *") : baseTitle);
}

void MainWindow::updateActionStates()
{
    const bool hasImages = m_viewModel->hasImages();
    const bool hasCurrentImage = m_viewModel->hasCurrentImage();
    const int currentIndex = m_viewModel->currentIndex();

    m_saveAction->setEnabled(hasCurrentImage);
    m_previousAction->setEnabled(hasImages && currentIndex > 0);
    m_nextAction->setEnabled(hasImages && currentIndex >= 0 && currentIndex < m_viewModel->imageCount() - 1);
    m_deleteAction->setEnabled(hasCurrentImage && m_canvas->selectedIndex() >= 0);
}

void MainWindow::setupUi()
{
    resize(1540, 920);
    setMinimumSize(1200, 760);

    QWidget *central = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(12);

    auto *splitter = new QSplitter(Qt::Horizontal, central);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(8);

    auto createPanel = [](const QString &titleText) {
        auto *panel = new QFrame;
        panel->setObjectName(QStringLiteral("panelCard"));
        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(14, 14, 14, 14);
        layout->setSpacing(10);

        auto *title = new QLabel(titleText, panel);
        title->setObjectName(QStringLiteral("panelTitle"));
        layout->addWidget(title);
        return qMakePair(panel, layout);
    };

    auto leftPanel = createPanel(QStringLiteral("图片列表"));
    m_imageListWidget = new QListWidget(leftPanel.first);
    m_imageListWidget->setAlternatingRowColors(false);
    m_imageListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    leftPanel.second->addWidget(m_imageListWidget);

    auto centerPanel = createPanel(QStringLiteral("标注画布"));
    auto *hintLabel = new QLabel(QStringLiteral("拖拽绘制矩形框进行标注，支持选中后按 Delete 删除"), centerPanel.first);
    hintLabel->setObjectName(QStringLiteral("hintLabel"));
    centerPanel.second->addWidget(hintLabel);

    // 类别选择栏
    auto *categoryLayout = new QHBoxLayout;
    auto *categoryLabel = new QLabel(QStringLiteral("当前类别："), centerPanel.first);
    categoryLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #374151;"));
    m_categoryComboBox = new QComboBox(centerPanel.first);
    m_categoryComboBox->setMinimumWidth(140);
    m_categoryComboBox->setStyleSheet(R"(
        QComboBox {
            border: 1px solid #E5E7EB;
            border-radius: 8px;
            padding: 6px 12px;
            background: #F9FAFB;
            color: #111827;
        }
        QComboBox:hover {
            border-color: #2563EB;
        }
    )");
    categoryLayout->addWidget(categoryLabel);
    categoryLayout->addWidget(m_categoryComboBox);
    categoryLayout->addStretch();
    centerPanel.second->addLayout(categoryLayout);

    m_canvas = new AnnotationCanvas(centerPanel.first);
    centerPanel.second->addWidget(m_canvas, 1);

    auto rightPanel = createPanel(QStringLiteral("当前图片标注框"));
    m_annotationListWidget = new QListWidget(rightPanel.first);
    m_annotationListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    rightPanel.second->addWidget(m_annotationListWidget);

    splitter->addWidget(leftPanel.first);
    splitter->addWidget(centerPanel.first);
    splitter->addWidget(rightPanel.first);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    splitter->setSizes({250, 900, 300});

    mainLayout->addWidget(splitter, 1);
    setCentralWidget(central);

    m_imageInfoLabel = new QLabel(QStringLiteral("当前图片：未打开"), this);
    m_countInfoLabel = new QLabel(QStringLiteral("标注框：0"), this);
    m_dirtyInfoLabel = new QLabel(QStringLiteral("状态：已保存"), this);
    statusBar()->addPermanentWidget(m_imageInfoLabel, 1);
    statusBar()->addPermanentWidget(m_countInfoLabel);
    statusBar()->addPermanentWidget(m_dirtyInfoLabel);
}

void MainWindow::setupActions()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("文件"));
    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("编辑"));
    QMenu *navigateMenu = menuBar()->addMenu(QStringLiteral("浏览"));
    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("视图"));
    QMenu *trainMenu = menuBar()->addMenu(QStringLiteral("模型"));
    QMenu *trainSubMenu = trainMenu->addMenu(QStringLiteral("训练与量化"));
    QMenu *inferSubMenu = trainMenu->addMenu(QStringLiteral("推理"));

    auto *toolbar = addToolBar(QStringLiteral("主工具栏"));
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20));

    m_openFolderAction = new QAction(style()->standardIcon(QStyle::SP_DirOpenIcon), QStringLiteral("打开文件夹"), this);
    m_saveAction = new QAction(style()->standardIcon(QStyle::SP_DialogSaveButton), QStringLiteral("保存标注"), this);
    m_previousAction = new QAction(style()->standardIcon(QStyle::SP_ArrowBack), QStringLiteral("上一张"), this);
    m_nextAction = new QAction(style()->standardIcon(QStyle::SP_ArrowForward), QStringLiteral("下一张"), this);
    m_deleteAction = new QAction(style()->standardIcon(QStyle::SP_TrashIcon), QStringLiteral("删除选中框"), this);
    m_trainAction = new QAction(style()->standardIcon(QStyle::SP_MediaPlay), QStringLiteral("模型训练..."), this);
    m_quantizeAction = new QAction(style()->standardIcon(QStyle::SP_MediaPlay), QStringLiteral("模型量化..."), this);
    m_inferenceAction = new QAction(style()->standardIcon(QStyle::SP_MediaPlay), QStringLiteral("打开推理窗口"), this);
    m_statisticsAction = new QAction(style()->standardIcon(QStyle::SP_DesktopIcon), QStringLiteral("统计面板..."), this);
    m_categoryAction = new QAction(style()->standardIcon(QStyle::SP_FileDialogListView), QStringLiteral("类别管理..."), this);
    m_datasetAction = new QAction(style()->standardIcon(QStyle::SP_DirIcon), QStringLiteral("数据集管理..."), this);

    m_statisticsAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+T")));

    m_openFolderAction->setShortcut(QKeySequence::Open);
    m_saveAction->setShortcut(QKeySequence::Save);
    m_previousAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Left));
    m_nextAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Right));
    m_deleteAction->setShortcut(QKeySequence::Delete);

    fileMenu->addAction(m_openFolderAction);
    fileMenu->addAction(m_saveAction);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("退出"), this, &QWidget::close, QKeySequence::Quit);

    editMenu->addAction(m_deleteAction);
    editMenu->addSeparator();
    editMenu->addAction(m_categoryAction);
    editMenu->addAction(m_datasetAction);
    editMenu->addSeparator();
    auto *undoAction = m_viewModel->undoStack()->createUndoAction(this);
    auto *redoAction = m_viewModel->undoStack()->createRedoAction(this);
    undoAction->setShortcut(QKeySequence::Undo);
    redoAction->setShortcut(QKeySequence::Redo);
    undoAction->setText(QStringLiteral("撤销"));
    redoAction->setText(QStringLiteral("重做"));
    editMenu->addAction(undoAction);
    editMenu->addAction(redoAction);
    navigateMenu->addAction(m_previousAction);
    navigateMenu->addAction(m_nextAction);

    // 视图菜单 - 缩放
    auto *zoomInAction = new QAction(QStringLiteral("放大"), this);
    auto *zoomOutAction = new QAction(QStringLiteral("缩小"), this);
    auto *resetViewAction = new QAction(QStringLiteral("重置视图"), this);
    zoomInAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Plus));
    zoomOutAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Minus));
    resetViewAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    viewMenu->addAction(zoomInAction);
    viewMenu->addAction(zoomOutAction);
    viewMenu->addAction(resetViewAction);

    connect(zoomInAction, &QAction::triggered, this, [this]() { m_canvas->zoomIn(); });
    connect(zoomOutAction, &QAction::triggered, this, [this]() { m_canvas->zoomOut(); });
    connect(resetViewAction, &QAction::triggered, this, [this]() { m_canvas->resetView(); });

    trainMenu->addAction(m_trainAction);
    trainMenu->addSeparator();
    trainSubMenu->addAction(m_quantizeAction);
    inferSubMenu->addAction(m_inferenceAction);
    trainMenu->addSeparator();
    trainMenu->addAction(m_statisticsAction);

    toolbar->addAction(m_openFolderAction);
    toolbar->addAction(m_saveAction);
    toolbar->addSeparator();
    toolbar->addAction(m_previousAction);
    toolbar->addAction(m_nextAction);
    toolbar->addSeparator();
    toolbar->addAction(m_deleteAction);
    toolbar->addSeparator();
    auto *modelToolBtn = toolbar->addAction(
        style()->standardIcon(QStyle::SP_MediaPlay),
        QStringLiteral("模型量化"));
    auto *inferToolBtn = toolbar->addAction(
        style()->standardIcon(QStyle::SP_MediaPlay),
        QStringLiteral("模型推理"));

    connect(modelToolBtn, &QAction::triggered, this, &MainWindow::openQuantizeDialog);
    connect(inferToolBtn, &QAction::triggered, this, &MainWindow::openInferenceDialog);

    auto *statsBtn = toolbar->addAction(
        style()->standardIcon(QStyle::SP_DesktopIcon),
        QStringLiteral("统计面板"));
    connect(statsBtn, &QAction::triggered, this, &MainWindow::openStatisticsDialog);
}

void MainWindow::setupConnections()
{
    connect(m_openFolderAction, &QAction::triggered, this, &MainWindow::openFolder);
    connect(m_saveAction, &QAction::triggered, this, &MainWindow::saveCurrent);
    connect(m_previousAction, &QAction::triggered, this, &MainWindow::onPreviousImage);
    connect(m_nextAction, &QAction::triggered, this, &MainWindow::onNextImage);
    connect(m_deleteAction, &QAction::triggered, this, &MainWindow::onDeleteSelectedAnnotation);

    connect(m_imageListWidget, &QListWidget::currentRowChanged, this, &MainWindow::onImageSelectionChanged);
    connect(m_annotationListWidget, &QListWidget::currentRowChanged, this, &MainWindow::onAnnotationSelectionChanged);

    connect(m_canvas, &AnnotationCanvas::annotationsChanged, this, &MainWindow::onCanvasAnnotationsChanged);
    connect(m_canvas, &AnnotationCanvas::selectionChanged, this, &MainWindow::onCanvasSelectionChanged);

    connect(m_viewModel, &AnnotationViewModel::imageListChanged, this, &MainWindow::refreshImageList);
    connect(m_viewModel, &AnnotationViewModel::currentImageChanged, this, &MainWindow::syncCurrentImage);
    connect(m_viewModel, &AnnotationViewModel::dirtyChanged, this, &MainWindow::updateStatusIndicators);
    connect(m_viewModel, &AnnotationViewModel::dirtyChanged, this, &MainWindow::updateActionStates);
    connect(m_viewModel, &AnnotationViewModel::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 5000);
    });

    connect(m_trainAction, &QAction::triggered, this, &MainWindow::openTrainingDialog);
    connect(m_quantizeAction, &QAction::triggered, this, &MainWindow::openQuantizeDialog);
    connect(m_inferenceAction, &QAction::triggered, this, &MainWindow::openInferenceDialog);
    connect(m_statisticsAction, &QAction::triggered, this, &MainWindow::openStatisticsDialog);
    connect(m_categoryAction, &QAction::triggered, this, &MainWindow::openCategoryDialog);
    connect(m_datasetAction, &QAction::triggered, this, &MainWindow::openDatasetDialog);
    connect(m_categoryComboBox, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &MainWindow::onActiveCategoryChanged);
    refreshCategoryComboBox();
}

void MainWindow::applyWindowStyle()
{
    setStyleSheet(QStringLiteral(R"(
        QMainWindow {
            background: #F5F7FB;
        }
        QMenuBar {
            background: #FFFFFF;
            color: #111827;
            border-bottom: 1px solid #E5E7EB;
        }
        QMenuBar::item {
            padding: 8px 12px;
            border-radius: 8px;
            margin: 4px;
        }
        QMenuBar::item:selected {
            background: #EEF2FF;
            color: #2563EB;
        }
        QToolBar {
            background: #FFFFFF;
            border: 1px solid #E5E7EB;
            border-radius: 14px;
            spacing: 6px;
            padding: 8px;
        }
        QToolButton {
            background: transparent;
            border: none;
            border-radius: 10px;
            padding: 8px 12px;
            color: #374151;
            font-weight: 600;
        }
        QToolButton:hover {
            background: #EEF2FF;
            color: #2563EB;
        }
        QToolButton:pressed {
            background: #DBEAFE;
        }
        QToolButton:disabled {
            color: #9CA3AF;
        }
        QFrame#panelCard {
            background: #FFFFFF;
            border: 1px solid #E5E7EB;
            border-radius: 18px;
        }
        QLabel#panelTitle {
            color: #111827;
            font-size: 16px;
            font-weight: 700;
            padding-left: 2px;
        }
        QLabel#hintLabel {
            color: #6B7280;
            background: #EEF2FF;
            border: 1px solid #DBEAFE;
            border-radius: 12px;
            padding: 10px 12px;
        }
        QListWidget {
            background: #F9FBFF;
            border: 1px solid #E5E7EB;
            border-radius: 14px;
            padding: 6px;
            color: #111827;
            outline: none;
        }
        QListWidget::item {
            padding: 10px 12px;
            margin: 4px 0;
            border-radius: 10px;
        }
        QListWidget::item:hover {
            background: #EEF2FF;
        }
        QListWidget::item:selected {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                        stop:0 #2563EB, stop:1 #3B82F6);
            color: white;
        }
        QStatusBar {
            background: #FFFFFF;
            border-top: 1px solid #E5E7EB;
            color: #374151;
        }
        QSplitter::handle {
            background: transparent;
        }
    )"));
}

void MainWindow::refreshAnnotationList()
{
    QSignalBlocker blocker(m_annotationListWidget);
    m_annotationListWidget->clear();

    const AnnotationList annotations = m_canvas->annotations();
    for (int i = 0; i < annotations.size(); ++i) {
        m_annotationListWidget->addItem(AnnotationData::annotationSummary(annotations.at(i), i));
    }

    m_annotationListWidget->setCurrentRow(m_canvas->selectedIndex());
}

bool MainWindow::confirmNavigateAway(const QString &targetAction)
{
    if (!m_viewModel->isDirty()) {
        return true;
    }

    QMessageBox messageBox(this);
    messageBox.setIcon(QMessageBox::Warning);
    messageBox.setWindowTitle(QStringLiteral("存在未保存标注"));
    messageBox.setText(QStringLiteral("当前图片的标注尚未保存。"));
    messageBox.setInformativeText(QStringLiteral("如果继续%1，未保存修改可能丢失。是否先保存？").arg(targetAction));
    QPushButton *saveButton = messageBox.addButton(QStringLiteral("先保存"), QMessageBox::AcceptRole);
    QPushButton *discardButton = messageBox.addButton(QStringLiteral("直接继续"), QMessageBox::DestructiveRole);
    QPushButton *cancelButton = messageBox.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    messageBox.exec();

    if (messageBox.clickedButton() == saveButton) {
        QString errorMessage;
        if (!m_viewModel->saveCurrent(&errorMessage)) {
            QMessageBox::critical(this, QStringLiteral("保存失败"), errorMessage);
            return false;
        }
        return true;
    }

    if (messageBox.clickedButton() == discardButton) {
        return true;
    }

    Q_UNUSED(cancelButton)
    return false;
}
