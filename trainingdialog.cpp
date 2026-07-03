#include "trainingdialog.h"

#include <QBoxLayout>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTextEdit>
// 新增缺失的头文件
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QTextCursor>
#include <QJsonObject>
#include <QDateTime>

#include "trainingprocess.h"
#include "statisticsmanager.h"

TrainingDialog::TrainingDialog(QWidget *parent)
    : QDialog(parent)
    , m_trainingProcess(new TrainingProcess(this))
    , m_isTraining(false)
{
    setWindowTitle(QStringLiteral("模型训练"));
    setMinimumSize(700, 550);
    resize(800, 600);

    setupUi();

    // 连接信号
    connect(m_trainingProcess, &TrainingProcess::outputReceived, this, &TrainingDialog::onOutputReceived);
    connect(m_trainingProcess, &TrainingProcess::errorReceived, this, &TrainingDialog::onErrorReceived);
    connect(m_trainingProcess, &TrainingProcess::trainingStarted, this, &TrainingDialog::onTrainingStarted);
    connect(m_trainingProcess, &TrainingProcess::trainingFinished, this, &TrainingDialog::onTrainingFinished);
    connect(m_trainingProcess, &TrainingProcess::trainingStatsReady, this, &TrainingDialog::onTrainingStatsReady);

    updateButtonStates();
}

TrainingDialog::~TrainingDialog()
{
}

void TrainingDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(16);

    // 数据集选择
    auto *datasetGroup = new QGroupBox(QStringLiteral("数据集"), this);
    auto *datasetLayout = new QHBoxLayout(datasetGroup);
    datasetLayout->setSpacing(12);

    m_datasetPathLabel = new QLabel(QStringLiteral("数据集目录:"), this);
    m_datasetPathEdit = new QLineEdit(this);
    m_datasetPathEdit->setPlaceholderText(QStringLiteral("选择包含 images/train 和 labels/train 的数据集目录"));
    m_datasetPathEdit->setReadOnly(true);

    m_browseButton = new QPushButton(QStringLiteral("浏览..."), this);
    connect(m_browseButton, &QPushButton::clicked, this, &TrainingDialog::onSelectDataset);

    datasetLayout->addWidget(m_datasetPathLabel);
    datasetLayout->addWidget(m_datasetPathEdit, 1);
    datasetLayout->addWidget(m_browseButton);

    // 训练参数
    auto *paramGroup = new QGroupBox(QStringLiteral("训练参数"), this);
    auto *paramLayout = new QFormLayout(paramGroup);
    paramLayout->setSpacing(12);
    paramLayout->setLabelAlignment(Qt::AlignLeft);

    m_epochsSpinBox = new QSpinBox(this);
    m_epochsSpinBox->setRange(1, 1000);
    m_epochsSpinBox->setValue(30);
    m_epochsSpinBox->setSuffix(QStringLiteral(" 轮"));

    m_batchSizeSpinBox = new QSpinBox(this);
    m_batchSizeSpinBox->setRange(1, 256);
    m_batchSizeSpinBox->setValue(16);
    m_batchSizeSpinBox->setSuffix(QStringLiteral(" 张"));

    m_lrSpinBox = new QDoubleSpinBox(this);
    m_lrSpinBox->setRange(0.00001, 1.0);
    m_lrSpinBox->setValue(0.001);
    m_lrSpinBox->setDecimals(5);
    m_lrSpinBox->setSingleStep(0.0001);

    m_valRatioSpinBox = new QDoubleSpinBox(this);
    m_valRatioSpinBox->setRange(0.0, 0.4);
    m_valRatioSpinBox->setValue(0.2);
    m_valRatioSpinBox->setDecimals(2);
    m_valRatioSpinBox->setSingleStep(0.05);
    m_valRatioSpinBox->setSuffix(QStringLiteral(" %1").arg(QStringLiteral("%")));

    paramLayout->addRow(QStringLiteral("训练轮数 (epochs):"), m_epochsSpinBox);
    paramLayout->addRow(QStringLiteral("批次大小 (batch_size):"), m_batchSizeSpinBox);
    paramLayout->addRow(QStringLiteral("学习率 (learning_rate):"), m_lrSpinBox);
    paramLayout->addRow(QStringLiteral("验证集比例 (val_ratio):"), m_valRatioSpinBox);

    // 日志输出
    auto *logGroup = new QGroupBox(QStringLiteral("训练日志"), this);
    auto *logLayout = new QVBoxLayout(logGroup);
    logLayout->setSpacing(8);

    m_logTextEdit = new QTextEdit(this);
    m_logTextEdit->setReadOnly(true);
    m_logTextEdit->setPlaceholderText(QStringLiteral("训练日志将在此显示..."));
    m_logTextEdit->setStyleSheet(QStringLiteral(R"(
        QTextEdit {
            background: #1E1E1E;
            color: #D4D4D4;
            font-family: 'Consolas', 'Courier New', monospace;
            font-size: 13px;
            border: 1px solid #3C3C3C;
            border-radius: 8px;
            padding: 10px;
        }
    )"));

    logLayout->addWidget(m_logTextEdit);

    // 按钮区域
    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(12);
    buttonLayout->addStretch();

    m_startButton = new QPushButton(QStringLiteral("开始训练"), this);
    m_startButton->setMinimumHeight(40);
    m_startButton->setStyleSheet(QStringLiteral(R"(
        QPushButton {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #34D399);
            color: white; border: none; border-radius: 10px; padding: 10px 24px; font-size: 15px; font-weight: 600;
        }
        QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #059669, stop:1 #10B981); }
        QPushButton:disabled { background: #9CA3AF; }
    )"));

    m_stopButton = new QPushButton(QStringLiteral("停止训练"), this);
    m_stopButton->setMinimumHeight(40);
    m_stopButton->setEnabled(false);
    m_stopButton->setStyleSheet(QStringLiteral(R"(
        QPushButton {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #EF4444, stop:1 #F87171);
            color: white; border: none; border-radius: 10px; padding: 10px 24px; font-size: 15px; font-weight: 600;
        }
        QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #DC2626, stop:1 #EF4444); }
        QPushButton:disabled { background: #9CA3AF; }
    )"));

    connect(m_startButton, &QPushButton::clicked, this, &TrainingDialog::onStartTraining);
    connect(m_stopButton, &QPushButton::clicked, this, &TrainingDialog::onStopTraining);

    buttonLayout->addWidget(m_startButton);
    buttonLayout->addWidget(m_stopButton);

    mainLayout->addWidget(datasetGroup);
    mainLayout->addWidget(paramGroup);
    mainLayout->addWidget(logGroup, 1);
    mainLayout->addLayout(buttonLayout);

    // 设置整体样式
    setStyleSheet(QStringLiteral("QDialog { background: #F5F7FB; }"));
}

void TrainingDialog::closeEvent(QCloseEvent *event)
{
    if (m_isTraining) {
        auto reply = QMessageBox::question(this, QStringLiteral("训练进行中"),
                                           QStringLiteral("训练正在进行中。确定要关闭并停止训练吗?"),
                                           QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

        if (reply == QMessageBox::Yes) {
            m_trainingProcess->stopTraining();
            event->accept();
        } else {
            event->ignore();
        }
    } else {
        event->accept();
    }
}

void TrainingDialog::onSelectDataset()
{
    QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择数据集目录"),
                                                    QString(), QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (!dir.isEmpty()) m_datasetPathEdit->setText(dir);
}

void TrainingDialog::onStartTraining()
{
    QString dataDir = m_datasetPathEdit->text().trimmed();
    if (dataDir.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先选择数据集目录!"));
        return;
    }

    TrainingProcess::TrainingParams params;
    params.dataDirectory = dataDir;
    params.epochs = m_epochsSpinBox->value();
    params.batchSize = m_batchSizeSpinBox->value();
    params.learningRate = m_lrSpinBox->value();
    params.valRatio = m_valRatioSpinBox->value();
    params.device = QStringLiteral("auto");

    m_lastParams = params;

    m_logTextEdit->clear();
    appendLog(QStringLiteral("初始化训练参数...\n"));
    appendLog(QStringLiteral("正在自动检测训练设备...\n"));
    m_trainingProcess->startTraining(params);
}

void TrainingDialog::onStopTraining()
{
    if (QMessageBox::question(this, QStringLiteral("确认停止"), QStringLiteral("确定要停止当前训练吗?"),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
        m_trainingProcess->stopTraining();
    }
}

void TrainingDialog::onOutputReceived(const QString &text) { appendLog(text); }
void TrainingDialog::onErrorReceived(const QString &text) { appendLog(QStringLiteral("<span style='color: #F87171;'>%1</span>").arg(text)); }

void TrainingDialog::onTrainingStarted()
{
    m_isTraining = true;
    updateButtonStates();
    appendLog(QStringLiteral("\n训练已启动!\n"));
}

void TrainingDialog::onTrainingFinished(bool success, const QString &message)
{
    m_isTraining = false;
    updateButtonStates();
    appendLog(QStringLiteral("\n%1\n").arg(QStringLiteral("=").repeated(50)));
    if (success) {
        appendLog(QStringLiteral("<span style='color: #34D399; font-weight: bold;'>✓ %1</span>\n").arg(message));
        QMessageBox::information(this, QStringLiteral("训练完成"), message);
    } else {
        appendLog(QStringLiteral("<span style='color: #F87171; font-weight: bold;'>✗ %1</span>\n").arg(message));
        QMessageBox::warning(this, QStringLiteral("训练失败"), message);
    }
}

void TrainingDialog::updateButtonStates()
{
    m_startButton->setEnabled(!m_isTraining);
    m_stopButton->setEnabled(m_isTraining);
    m_browseButton->setEnabled(!m_isTraining);
    m_epochsSpinBox->setEnabled(!m_isTraining);
    m_batchSizeSpinBox->setEnabled(!m_isTraining);
    m_lrSpinBox->setEnabled(!m_isTraining);
    m_valRatioSpinBox->setEnabled(!m_isTraining);
    m_datasetPathEdit->setEnabled(!m_isTraining);
}

void TrainingDialog::appendLog(const QString &text)
{
    m_logTextEdit->append(text);
    QTextCursor cursor = m_logTextEdit->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_logTextEdit->setTextCursor(cursor);
}

void TrainingDialog::onTrainingStatsReady(const QJsonObject &stats)
{
    TrainingRecord record;
    record.modelName = stats.value("model_name").toString();
    record.datasetPath = stats.value("dataset_path").toString();
    record.epochs = stats.value("epochs").toInt(m_lastParams.epochs);
    record.batchSize = stats.value("batch_size").toInt(m_lastParams.batchSize);
    record.learningRate = stats.value("learning_rate").toDouble(m_lastParams.learningRate);
    record.imageSize = stats.value("image_size").toInt(m_lastParams.imageSize);
    record.device = stats.value("device").toString();
    record.bestMap = stats.value("best_map").toDouble(-1.0);
    record.trainingTimeSec = stats.value("training_time_sec").toDouble(0.0);
    record.status = stats.value("success").toBool() ? QStringLiteral("success") : QStringLiteral("failed");
    record.createdAt = QDateTime::currentDateTime().toString(Qt::ISODate);

    StatisticsManager::instance().addTrainingRecord(record);
}
