#include "statisticsdialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTabWidget>
#include <QTableWidget>
#include <QPushButton>
#include <QLabel>
#include <QHeaderView>
#include <QFileDialog>
#include <QMessageBox>
#include <QFileInfo>
#include <QAbstractItemView>

#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QValueAxis>
#include <QtCharts/QCategoryAxis>
#include <QtCharts/QSplineSeries>
#include <QtCharts/QChart>

#include "statisticsmanager.h"

StatisticsDialog::StatisticsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("训练与推理统计面板"));
    setMinimumSize(960, 720);
    resize(1100, 780);
    setupUi();
    loadData();
}

StatisticsDialog::~StatisticsDialog() {}

void StatisticsDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(14);

    // ---- 工具栏 ----
    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(10);

    // 辅助：创建工具栏按钮
    auto makeBtn = [](const QString &text) -> QPushButton* {
        auto *btn = new QPushButton(text);
        btn->setStyleSheet(R"(
            QPushButton { background:#E5E7EB; color:#374151; border:none; border-radius:8px; padding:8px 16px; font-weight:500; }
            QPushButton:hover { background:#D1D5DB; }
        )");
        return btn;
    };

    auto *refreshBtn = new QPushButton(QStringLiteral("刷新"));
    refreshBtn->setStyleSheet(R"(
        QPushButton { background:#2563EB; color:white; border:none; border-radius:8px; padding:8px 18px; font-weight:600; }
        QPushButton:hover { background:#1D4ED8; }
    )");
    connect(refreshBtn, &QPushButton::clicked, this, &StatisticsDialog::onRefresh);

    auto *clearTrainBtn = makeBtn(QStringLiteral("清空训练记录"));
    connect(clearTrainBtn, &QPushButton::clicked, this, &StatisticsDialog::onClearTraining);

    auto *clearInferBtn = makeBtn(QStringLiteral("清空推理记录"));
    connect(clearInferBtn, &QPushButton::clicked, this, &StatisticsDialog::onClearInference);

    auto *exportTrainBtn = makeBtn(QStringLiteral("导出训练 CSV"));
    connect(exportTrainBtn, &QPushButton::clicked, this, &StatisticsDialog::onExportTraining);

    auto *exportInferBtn = makeBtn(QStringLiteral("导出推理 CSV"));
    connect(exportInferBtn, &QPushButton::clicked, this, &StatisticsDialog::onExportInference);

    toolbar->addWidget(refreshBtn);
    toolbar->addWidget(clearTrainBtn);
    toolbar->addWidget(clearInferBtn);
    toolbar->addSpacing(20);
    toolbar->addWidget(exportTrainBtn);
    toolbar->addWidget(exportInferBtn);
    toolbar->addStretch();

    // ---- Tab Widget ----
    auto *tabWidget = new QTabWidget(this);

    // === 训练统计 Tab ===
    m_trainingTab = new QWidget();
    auto *trainLayout = new QVBoxLayout(m_trainingTab);
    trainLayout->setSpacing(10);

    // 图表区
    m_trainingChartView = new QChartView();
    m_trainingChartView->setRenderHint(QPainter::Antialiasing);
    m_trainingChartView->setMinimumHeight(220);
    trainLayout->addWidget(new QLabel(QStringLiteral("mAP 曲线")));
    trainLayout->addWidget(m_trainingChartView);

    // 表格区
    m_trainingTable = new QTableWidget();
    m_trainingTable->setColumnCount(10);
    m_trainingTable->setHorizontalHeaderLabels({
        QStringLiteral("ID"), QStringLiteral("模型名"), QStringLiteral("数据集"),
        QStringLiteral("Epochs"), QStringLiteral("Batch"), QStringLiteral("学习率"),
        QStringLiteral("mAP"), QStringLiteral("耗时(s)"), QStringLiteral("状态"), QStringLiteral("时间")
    });
    m_trainingTable->horizontalHeader()->setStretchLastSection(true);
    m_trainingTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_trainingTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_trainingTable->setAlternatingRowColors(true);
    trainLayout->addWidget(new QLabel(QStringLiteral("训练记录")));
    trainLayout->addWidget(m_trainingTable, 1);
    
    // 监听表格行选中改变事件，动态显示选中模型的 Epoch 训练曲线图
    connect(m_trainingTable, &QTableWidget::itemSelectionChanged,
            this, &StatisticsDialog::onTrainingTableSelectionChanged);

    // === 推理统计 Tab ===
    m_inferenceTab = new QWidget();
    auto *inferLayout = new QVBoxLayout(m_inferenceTab);
    inferLayout->setSpacing(10);

    // 图表区
    m_inferenceChartView = new QChartView();
    m_inferenceChartView->setRenderHint(QPainter::Antialiasing);
    m_inferenceChartView->setMinimumHeight(220);
    inferLayout->addWidget(new QLabel(QStringLiteral("检测数量 / 平均置信度")));
    inferLayout->addWidget(m_inferenceChartView);

    // 表格区
    m_inferenceTable = new QTableWidget();
    m_inferenceTable->setColumnCount(10);
    m_inferenceTable->setHorizontalHeaderLabels({
        QStringLiteral("ID"), QStringLiteral("模型"), QStringLiteral("图片"),
        QStringLiteral("检测数"), QStringLiteral("平均置信度"), QStringLiteral("耗时(ms)"),
        QStringLiteral("Conf阈值"), QStringLiteral("IoU阈值"), QStringLiteral("状态"), QStringLiteral("时间")
    });
    m_inferenceTable->horizontalHeader()->setStretchLastSection(true);
    m_inferenceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_inferenceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_inferenceTable->setAlternatingRowColors(true);
    inferLayout->addWidget(new QLabel(QStringLiteral("推理记录")));
    inferLayout->addWidget(m_inferenceTable, 1);

    tabWidget->addTab(m_trainingTab, QStringLiteral("训练统计"));
    tabWidget->addTab(m_inferenceTab, QStringLiteral("推理统计"));

    mainLayout->addLayout(toolbar);
    mainLayout->addWidget(tabWidget, 1);

    setStyleSheet(QStringLiteral(R"(
        QDialog { background: #F5F7FB; }
        QTableWidget { background: white; border: 1px solid #E5E7EB; border-radius: 12px; padding: 4px; font-size: 13px; }
        QHeaderView::section { background: #F3F4F6; color: #374151; font-weight: 600; padding: 8px; border: none; }
        QLabel { color: #111827; font-size: 14px; font-weight: 600; }
        QTabWidget::pane { border: 1px solid #E5E7EB; border-radius: 12px; background: white; margin-top: -1px; }
        QTabBar::tab { padding: 10px 20px; font-weight: 600; color: #6B7280; }
        QTabBar::tab:selected { color: #2563EB; border-bottom: 2px solid #2563EB; }
    )"));
}

void StatisticsDialog::loadData()
{
    // 加载训练记录到表格
    QVector<TrainingRecord> trainRecords = StatisticsManager::instance().getAllTrainingRecords();
    m_trainingTable->setRowCount(trainRecords.size());
    for (int i = 0; i < trainRecords.size(); ++i) {
        const TrainingRecord &r = trainRecords.at(i);
        m_trainingTable->setItem(i, 0, new QTableWidgetItem(QString::number(r.id)));
        m_trainingTable->setItem(i, 1, new QTableWidgetItem(r.modelName));
        m_trainingTable->setItem(i, 2, new QTableWidgetItem(QFileInfo(r.datasetPath).fileName()));
        m_trainingTable->setItem(i, 3, new QTableWidgetItem(QString::number(r.epochs)));
        m_trainingTable->setItem(i, 4, new QTableWidgetItem(QString::number(r.batchSize)));
        m_trainingTable->setItem(i, 5, new QTableWidgetItem(QString::number(r.learningRate, 'f', 5)));

        auto *mapItem = new QTableWidgetItem(r.bestMap >= 0 ? QString::number(r.bestMap, 'f', 4) : QStringLiteral("-"));
        if (r.bestMap >= 0) {
            mapItem->setBackground(r.bestMap >= 0.5 ? QColor("#ECFDF5") : QColor("#FEF3C7"));
            mapItem->setForeground(r.bestMap >= 0.5 ? QColor("#065F46") : QColor("#92400E"));
        }
        m_trainingTable->setItem(i, 6, mapItem);
        m_trainingTable->setItem(i, 7, new QTableWidgetItem(QString::number(r.trainingTimeSec, 'f', 1)));
        m_trainingTable->setItem(i, 8, new QTableWidgetItem(r.status));
        m_trainingTable->setItem(i, 9, new QTableWidgetItem(r.createdAt));
    }
    for (int c = 0; c < 9; ++c) m_trainingTable->resizeColumnToContents(c);

    // 加载推理记录到表格
    QVector<InferenceRecord> inferRecords = StatisticsManager::instance().getAllInferenceRecords();
    m_inferenceTable->setRowCount(inferRecords.size());
    for (int i = 0; i < inferRecords.size(); ++i) {
        const InferenceRecord &r = inferRecords.at(i);
        m_inferenceTable->setItem(i, 0, new QTableWidgetItem(QString::number(r.id)));
        m_inferenceTable->setItem(i, 1, new QTableWidgetItem(QFileInfo(r.modelPath).fileName()));
        m_inferenceTable->setItem(i, 2, new QTableWidgetItem(QFileInfo(r.imagePath).fileName()));
        m_inferenceTable->setItem(i, 3, new QTableWidgetItem(QString::number(r.detectionCount)));
        m_inferenceTable->setItem(i, 4, new QTableWidgetItem(QString::number(r.avgConfidence, 'f', 3)));
        m_inferenceTable->setItem(i, 5, new QTableWidgetItem(QString::number(r.inferenceTimeMs, 'f', 1)));
        m_inferenceTable->setItem(i, 6, new QTableWidgetItem(QString::number(r.confThreshold, 'f', 2)));
        m_inferenceTable->setItem(i, 7, new QTableWidgetItem(QString::number(r.iouThreshold, 'f', 2)));
        m_inferenceTable->setItem(i, 8, new QTableWidgetItem(r.status));
        m_inferenceTable->setItem(i, 9, new QTableWidgetItem(r.createdAt));
    }
    for (int c = 0; c < 9; ++c) m_inferenceTable->resizeColumnToContents(c);

    // 刷新图表
    rebuildTrainingChart();
    rebuildInferenceChart();
}

void StatisticsDialog::rebuildTrainingChart()
{
    QVector<TrainingRecord> records = StatisticsManager::instance().getAllTrainingRecords();
    auto *series = new QLineSeries();
    series->setName(QStringLiteral("mAP50-95"));
    
    // 提升视觉美观度与稳健性：开启数据点和标签显示，即便只有一个数据点也能清晰在图表上以圆点形式呈现！
    series->setPointsVisible(true);
    series->setPointLabelsVisible(true);
    series->setPointLabelsFormat(QStringLiteral("@yPoint"));

    QVector<QPointF> points;
    for (int i = 0; i < records.size(); ++i) {
        if (records[i].bestMap >= 0) {
            points.append(QPointF(i + 1, records[i].bestMap));
        }
    }
    series->replace(points);

    auto *chart = new QChart();
    chart->addSeries(series);
    chart->setTitle(QStringLiteral("各训练轮次最佳 mAP"));
    chart->setTitleFont(QFont(QStringLiteral("Microsoft YaHei"), 10, QFont::Bold));
    chart->setBackgroundBrush(QBrush(QColor("#FFFFFF")));
    chart->setPlotAreaBackgroundBrush(QBrush(QColor("#F9FBFF")));

    auto *axisX = new QValueAxis;
    axisX->setTitleText(QStringLiteral("训练序号"));
    axisX->setLabelFormat("%d"); // 格式化为整数
    axisX->setMin(0);
    if (!points.isEmpty()) {
        axisX->setMax(points.last().x() + 1);
        // 动态计算刻度数量，防止生成浮点数刻度线
        int maxVal = static_cast<int>(points.last().x());
        axisX->setTickCount(maxVal + 2);
    } else {
        axisX->setMax(5);
        axisX->setTickCount(6);
    }
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis;
    axisY->setTitleText(QStringLiteral("mAP"));
    axisY->setLabelFormat("%.2f");
    axisY->setMin(0);
    axisY->setMax(1.0);
    axisY->setTickCount(6); // 0.00, 0.20, 0.40, 0.60, 0.80, 1.00 四个分度
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    m_trainingChartView->setChart(chart);
}

void StatisticsDialog::rebuildInferenceChart()
{
    QVector<InferenceRecord> records = StatisticsManager::instance().getAllInferenceRecords();
    if (records.isEmpty()) {
        m_inferenceChartView->setChart(new QChart());
        return;
    }

    // Bar series: detection counts
    auto *barSet = new QBarSet(QStringLiteral("检测数"));
    QBarSeries *barSeries = new QBarSeries();
    barSeries->setName(QStringLiteral("检测数量"));

    // Line series: avg confidence
    auto *lineSeries = new QLineSeries();
    lineSeries->setName(QStringLiteral("平均置信度"));
    lineSeries->setPointsVisible(true); // 开启置信度点显示

    QStringList labels;
    for (int i = 0; i < records.size() && i < 20; ++i) {
        barSet->append(records[i].detectionCount);
        lineSeries->append(i + 1, records[i].avgConfidence);
        labels.append(QStringLiteral("#%1").arg(records[i].id));
    }
    barSeries->append(barSet);

    auto *chart = new QChart();
    chart->addSeries(barSeries);
    chart->addSeries(lineSeries);
    chart->setTitle(QStringLiteral("最近 20 次推理检测数与置信度"));
    chart->setTitleFont(QFont(QStringLiteral("Microsoft YaHei"), 10, QFont::Bold));
    chart->setBackgroundBrush(QBrush(QColor("#FFFFFF")));
    chart->setPlotAreaBackgroundBrush(QBrush(QColor("#F9FBFF")));

    auto *axisX = new QCategoryAxis();
    axisX->setTitleText(QStringLiteral("推理序号"));
    for (int i = 0; i < labels.size(); ++i) {
        axisX->append(labels[i], i);
    }
    chart->addAxis(axisX, Qt::AlignBottom);
    barSeries->attachAxis(axisX);
    lineSeries->attachAxis(axisX);

    auto *axisYLeft = new QValueAxis();
    axisYLeft->setTitleText(QStringLiteral("检测数"));
    axisYLeft->setMin(0);
    chart->addAxis(axisYLeft, Qt::AlignLeft);
    barSeries->attachAxis(axisYLeft);

    auto *axisYRight = new QValueAxis();
    axisYRight->setTitleText(QStringLiteral("置信度"));
    axisYRight->setMin(0);
    axisYRight->setMax(1.0);
    chart->addAxis(axisYRight, Qt::AlignRight);
    lineSeries->attachAxis(axisYRight);

    m_inferenceChartView->setChart(chart);
}

void StatisticsDialog::onRefresh()
{
    loadData();
}

void StatisticsDialog::onClearTraining()
{
    if (QMessageBox::question(this, QStringLiteral("确认清空"),
        QStringLiteral("确定要清空所有训练记录吗？此操作不可恢复。")) == QMessageBox::Yes) {
        StatisticsManager::instance().clearTrainingRecords();
        loadData();
    }
}

void StatisticsDialog::onClearInference()
{
    if (QMessageBox::question(this, QStringLiteral("确认清空"),
        QStringLiteral("确定要清空所有推理记录吗？此操作不可恢复。")) == QMessageBox::Yes) {
        StatisticsManager::instance().clearInferenceRecords();
        loadData();
    }
}

void StatisticsDialog::onExportTraining()
{
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出训练记录"),
        QStringLiteral("training_records.csv"), QStringLiteral("CSV 文件 (*.csv)"));
    if (!path.isEmpty()) {
        if (StatisticsManager::instance().exportTrainingRecordsToCsv(path))
            QMessageBox::information(this, QStringLiteral("导出成功"), QStringLiteral("训练记录已导出到:\n%1").arg(path));
        else
            QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("导出训练记录失败。"));
    }
}

void StatisticsDialog::onExportInference()
{
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出推理记录"),
        QStringLiteral("inference_records.csv"), QStringLiteral("CSV 文件 (*.csv)"));
    if (!path.isEmpty()) {
        if (StatisticsManager::instance().exportInferenceRecordsToCsv(path))
            QMessageBox::information(this, QStringLiteral("导出成功"), QStringLiteral("推理记录已导出到:\n%1").arg(path));
        else
            QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("导出推理记录失败。"));
    }
}

void StatisticsDialog::onTrainingTableSelectionChanged()
{
    QList<QTableWidgetItem*> selected = m_trainingTable->selectedItems();
    if (selected.isEmpty()) {
        // 如果未选中任何训练记录，默认显示全部训练的历史最佳 mAP 对比折线图
        rebuildTrainingChart();
        return;
    }

    // 获取选中行的行号，读取其模型名称
    int row = selected.first()->row();
    QTableWidgetItem *modelItem = m_trainingTable->item(row, 1);
    if (!modelItem) {
        rebuildTrainingChart();
        return;
    }

    QString modelName = modelItem->text().trimmed();
    if (modelName.isEmpty() || modelName == QStringLiteral("unknown")) {
        rebuildTrainingChart();
        return;
    }

    rebuildEpochChart(modelName);
}

void StatisticsDialog::rebuildEpochChart(const QString &modelName)
{
    // 智能定位 results.csv 的位置，以支持多种运行路径
    QString resultsPath;
    QStringList bases = {
        QCoreApplication::applicationDirPath() + QStringLiteral("/runs/train/") + modelName + QStringLiteral("/results.csv"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/../runs/train/") + modelName + QStringLiteral("/results.csv"),
        QDir::currentPath() + QStringLiteral("/runs/train/") + modelName + QStringLiteral("/results.csv")
    };
    for (const QString &path : bases) {
        if (QFile::exists(path)) {
            resultsPath = QDir::toNativeSeparators(path);
            break;
        }
    }

    // 若未找到对应的详细训练 CSV 记录，则退回到默认的全局折线图
    if (resultsPath.isEmpty()) {
        rebuildTrainingChart();
        return;
    }

    QFile file(resultsPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        rebuildTrainingChart();
        return;
    }

    QTextStream in(&file);
    if (in.atEnd()) {
        rebuildTrainingChart();
        return;
    }

    // 解析 CSV 列首部标题
    QString headerLine = in.readLine();
    QStringList headers = headerLine.split(QLatin1Char(','));
    for (int i = 0; i < headers.size(); ++i) {
        headers[i] = headers[i].trimmed();
    }

    int epochIdx = -1;
    int mapIdx = -1;
    for (int i = 0; i < headers.size(); ++i) {
        if (headers[i] == QStringLiteral("epoch")) {
            epochIdx = i;
        } else if (headers[i].contains(QStringLiteral("mAP50-95"))) {
            mapIdx = i;
        }
    }

    if (epochIdx == -1 || mapIdx == -1) {
        rebuildTrainingChart();
        return;
    }

    // 逐行解析每一轮 Epoch 的性能数据
    QVector<QPointF> points;
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (line.trimmed().isEmpty()) continue;
        QStringList fields = line.split(QLatin1Char(','));
        if (fields.size() <= qMax(epochIdx, mapIdx)) continue;

        bool ok1, ok2;
        double epoch = fields[epochIdx].trimmed().toDouble(&ok1);
        double mapVal = fields[mapIdx].trimmed().toDouble(&ok2);
        if (ok1 && ok2) {
            points.append(QPointF(epoch, mapVal));
        }
    }
    file.close();

    if (points.isEmpty()) {
        rebuildTrainingChart();
        return;
    }

    // 构建各 Epoch 的训练收敛曲线图
    auto *series = new QLineSeries();
    series->setName(QStringLiteral("mAP50-95"));
    series->setPointsVisible(true);

    // 如果总轮数较少，显示具体数值标签；若轮数太多则隐藏标签，防范重叠遮挡
    if (points.size() <= 15) {
        series->setPointLabelsVisible(true);
        series->setPointLabelsFormat(QStringLiteral("@yPoint"));
    } else {
        series->setPointLabelsVisible(false);
    }
    series->replace(points);

    auto *chart = new QChart();
    chart->addSeries(series);
    chart->setTitle(QStringLiteral("模型 [%1] 的各 Epoch 训练收敛曲线").arg(modelName));
    chart->setTitleFont(QFont(QStringLiteral("Microsoft YaHei"), 10, QFont::Bold));
    chart->setBackgroundBrush(QBrush(QColor("#FFFFFF")));
    chart->setPlotAreaBackgroundBrush(QBrush(QColor("#F9FBFF")));

    // 格式化横坐标为 Epoch 轮数
    auto *axisX = new QValueAxis;
    axisX->setTitleText(QStringLiteral("Epoch 轮次"));
    axisX->setLabelFormat("%d");
    axisX->setMin(0);
    axisX->setMax(points.last().x());
    
    // 自适应 X 轴刻度数量
    int tickCount = qMin(static_cast<int>(points.last().x()) + 1, 11);
    axisX->setTickCount(tickCount);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    // 格式化纵坐标为 mAP
    auto *axisY = new QValueAxis;
    axisY->setTitleText(QStringLiteral("mAP"));
    axisY->setLabelFormat("%.2f");
    axisY->setMin(0);
    axisY->setMax(1.0);
    axisY->setTickCount(6);
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    m_trainingChartView->setChart(chart);
}
