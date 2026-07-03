#include "quantizedialog.h"

#include <QBoxLayout>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTextEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QTextCursor>

#include "quantizeprocess.h"

QuantizeDialog::QuantizeDialog(QWidget *parent)
    : QDialog(parent)
    , m_quantizeProcess(new QuantizeProcess(this))
    , m_isQuantizing(false)
{
    setWindowTitle(QStringLiteral("模型量化"));
    setMinimumSize(700, 580);
    resize(800, 620);

    setupUi();

    connect(m_quantizeProcess, &QuantizeProcess::outputReceived,
            this, &QuantizeDialog::onOutputReceived);
    connect(m_quantizeProcess, &QuantizeProcess::errorReceived,
            this, &QuantizeDialog::onErrorReceived);
    connect(m_quantizeProcess, &QuantizeProcess::quantizeStarted,
            this, &QuantizeDialog::onQuantizeStarted);
    connect(m_quantizeProcess, &QuantizeProcess::quantizeFinished,
            this, &QuantizeDialog::onQuantizeFinished);

    // 填充默认模型路径
    QString defaultModel = findDefaultModel();
    if (!defaultModel.isEmpty())
        m_modelPathEdit->setText(defaultModel);

    updateButtonStates();
}

QuantizeDialog::~QuantizeDialog() {}

QString QuantizeDialog::findDefaultModel()
{
    // 查找 runs/train/bicycle_model/weights/best.pt
    QStringList candidates = {
        "runs/train/bicycle_model/weights/best.pt",
        "runs/train/bicycle_model/weights/last.pt",
    };
    for (const QString &c : candidates) {
        QFileInfo fi(c);
        if (fi.exists()) return fi.absoluteFilePath();
    }
    return QString();
}

void QuantizeDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(16);

    // ---- 模型选择 ----
    auto *modelGroup = new QGroupBox(QStringLiteral("模型"), this);
    auto *modelLayout = new QHBoxLayout(modelGroup);
    modelLayout->setSpacing(12);

    m_modelPathLabel = new QLabel(QStringLiteral("模型文件:"), this);
    m_modelPathEdit = new QLineEdit(this);
    m_modelPathEdit->setPlaceholderText(QStringLiteral("选择 .pt 模型文件"));
    m_modelPathEdit->setReadOnly(true);

    m_browseModelButton = new QPushButton(QStringLiteral("浏览..."), this);
    connect(m_browseModelButton, &QPushButton::clicked,
            this, &QuantizeDialog::onSelectModel);

    modelLayout->addWidget(m_modelPathLabel);
    modelLayout->addWidget(m_modelPathEdit, 1);
    modelLayout->addWidget(m_browseModelButton);

    // ---- 数据集 (INT8/QAT 用) ----
    auto *datasetGroup = new QGroupBox(QStringLiteral("数据集 (INT8/QAT 标定用，可不填)"), this);
    auto *datasetLayout = new QHBoxLayout(datasetGroup);
    datasetLayout->setSpacing(12);

    m_datasetPathLabel = new QLabel(QStringLiteral("数据集目录:"), this);
    m_datasetPathEdit = new QLineEdit(this);
    m_datasetPathEdit->setPlaceholderText(QStringLiteral("选择数据集目录 (用于 INT8 标定或 QAT 训练)"));
    m_datasetPathEdit->setReadOnly(true);

    m_browseDatasetButton = new QPushButton(QStringLiteral("浏览..."), this);
    connect(m_browseDatasetButton, &QPushButton::clicked,
            this, &QuantizeDialog::onSelectDataset);

    datasetLayout->addWidget(m_datasetPathLabel);
    datasetLayout->addWidget(m_datasetPathEdit, 1);
    datasetLayout->addWidget(m_browseDatasetButton);

    // ---- 量化参数 ----
    auto *paramGroup = new QGroupBox(QStringLiteral("量化参数"), this);
    auto *paramLayout = new QFormLayout(paramGroup);
    paramLayout->setSpacing(12);
    paramLayout->setLabelAlignment(Qt::AlignLeft);

    m_formatComboBox = new QComboBox(this);
    m_formatComboBox->addItems({QStringLiteral("tensorrt"), QStringLiteral("onnx"),
                                 QStringLiteral("torchscript"), QStringLiteral("openvino")});

    m_quantModeComboBox = new QComboBox(this);
    m_quantModeComboBox->addItems({QStringLiteral("FP16 (半精度)"),
                                   QStringLiteral("INT8 (标定量化)"),
                                   QStringLiteral("QAT (量化感知训练)")});
    m_quantModeComboBox->setToolTip(
        QStringLiteral("FP16: 速度最快，精度接近全精度\n"
                        "INT8: 需要数据集标定，推理最快\n"
                        "QAT: 需要额外训练，效果最好"));

    m_batchSizeSpinBox = new QSpinBox(this);
    m_batchSizeSpinBox->setRange(1, 128);
    m_batchSizeSpinBox->setValue(1);
    m_batchSizeSpinBox->setSuffix(QStringLiteral(" 张"));

    mImgSizeSpinBox = new QSpinBox(this);
    mImgSizeSpinBox->setRange(320, 1280);
    mImgSizeSpinBox->setValue(640);
    mImgSizeSpinBox->setSingleStep(32);
    mImgSizeSpinBox->setSuffix(QStringLiteral(" px"));

    m_epochsSpinBox = new QSpinBox(this);
    m_epochsSpinBox->setRange(1, 100);
    m_epochsSpinBox->setValue(10);
    m_epochsSpinBox->setSuffix(QStringLiteral(" 轮 (QAT 用)"));
    m_epochsSpinBox->setToolTip(QStringLiteral("仅 QAT 模式使用"));

    m_deviceComboBox = new QComboBox(this);
    m_deviceComboBox->addItems({QStringLiteral("0 (GPU)"), QStringLiteral("cpu")});

    paramLayout->addRow(QStringLiteral("导出格式:"), m_formatComboBox);
    paramLayout->addRow(QStringLiteral("量化模式:"), m_quantModeComboBox);
    paramLayout->addRow(QStringLiteral("批次大小:"), m_batchSizeSpinBox);
    paramLayout->addRow(QStringLiteral("图片尺寸:"), mImgSizeSpinBox);
    paramLayout->addRow(QStringLiteral("QAT 训练轮数:"), m_epochsSpinBox);
    paramLayout->addRow(QStringLiteral("运行设备:"), m_deviceComboBox);

    // ---- 日志 ----
    auto *logGroup = new QGroupBox(QStringLiteral("量化日志"), this);
    auto *logLayout = new QVBoxLayout(logGroup);
    logLayout->setSpacing(8);

    m_logTextEdit = new QTextEdit(this);
    m_logTextEdit->setReadOnly(true);
    m_logTextEdit->setPlaceholderText(QStringLiteral("量化日志将在此显示..."));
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

    // ---- 按钮 ----
    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(12);
    buttonLayout->addStretch();

    m_startButton = new QPushButton(QStringLiteral("开始量化"), this);
    m_startButton->setMinimumHeight(40);
    m_startButton->setStyleSheet(QStringLiteral(R"(
        QPushButton {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #34D399);
            color: white; border: none; border-radius: 10px; padding: 10px 24px; font-size: 15px; font-weight: 600;
        }
        QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #059669, stop:1 #10B981); }
        QPushButton:disabled { background: #9CA3AF; }
    )"));

    m_stopButton = new QPushButton(QStringLiteral("停止量化"), this);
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

    connect(m_startButton, &QPushButton::clicked,
            this, &QuantizeDialog::onStartQuantize);
    connect(m_stopButton, &QPushButton::clicked,
            this, &QuantizeDialog::onStopQuantize);

    buttonLayout->addWidget(m_startButton);
    buttonLayout->addWidget(m_stopButton);

    mainLayout->addWidget(modelGroup);
    mainLayout->addWidget(datasetGroup);
    mainLayout->addWidget(paramGroup);
    mainLayout->addWidget(logGroup, 1);
    mainLayout->addLayout(buttonLayout);

    setStyleSheet(QStringLiteral("QDialog { background: #F5F7FB; }"));
}

void QuantizeDialog::closeEvent(QCloseEvent *event)
{
    if (m_isQuantizing) {
        auto reply = QMessageBox::question(
            this, QStringLiteral("量化进行中"),
            QStringLiteral("量化正在进行中。确定要关闭并停止量化吗?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            m_quantizeProcess->stopQuantize();
            event->accept();
        } else {
            event->ignore();
        }
    } else {
        event->accept();
    }
}

void QuantizeDialog::onSelectModel()
{
    QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择 YOLO 模型"),
        QString(), QStringLiteral("模型文件 (*.pt *.onnx *.torchscript);;所有文件 (*)"));
    if (!path.isEmpty())
        m_modelPathEdit->setText(path);
}

void QuantizeDialog::onSelectDataset()
{
    QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择数据集目录"), QString(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (!dir.isEmpty())
        m_datasetPathEdit->setText(dir);
}

void QuantizeDialog::onStartQuantize()
{
    QString modelPath = m_modelPathEdit->text().trimmed();
    if (modelPath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("请先选择模型文件!"));
        return;
    }

    QFileInfo fi(modelPath);
    if (!fi.exists()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("模型文件不存在: %1").arg(modelPath));
        return;
    }

    QString quantModeStr;
    switch (m_quantModeComboBox->currentIndex()) {
        case 0: quantModeStr = "fp16"; break;
        case 1: quantModeStr = "int8"; break;
        case 2: quantModeStr = "qat"; break;
    }

    QString deviceStr = (m_deviceComboBox->currentIndex() == 0) ? "0" : "cpu";

    QuantizeProcess::QuantizeParams params;
    params.modelPath = modelPath;
    params.dataDirectory = m_datasetPathEdit->text().trimmed();
    params.format = m_formatComboBox->currentText();
    params.quantMode = quantModeStr;
    params.batchSize = m_batchSizeSpinBox->value();
    params.imgSize = mImgSizeSpinBox->value();
    params.qatEpochs = m_epochsSpinBox->value();
    params.device = deviceStr;

    m_logTextEdit->clear();
    appendLog(QStringLiteral("初始化量化参数...\n"));
    appendLog(QStringLiteral("量化模式: %1\n").arg(quantModeStr));
    appendLog(QStringLiteral("导出格式: %1\n").arg(params.format));
    appendLog(QStringLiteral("设备: %1\n\n").arg(deviceStr));

    m_quantizeProcess->startQuantize(params);
}

void QuantizeDialog::onStopQuantize()
{
    if (QMessageBox::question(this, QStringLiteral("确认停止"),
                              QStringLiteral("确定要停止当前量化吗?"),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) == QMessageBox::Yes) {
        m_quantizeProcess->stopQuantize();
    }
}

void QuantizeDialog::onOutputReceived(const QString &text)
{
    appendLog(text);
}

void QuantizeDialog::onErrorReceived(const QString &text)
{
    appendLog(QStringLiteral("<span style='color: #F87171;'>%1</span>").arg(text));
}

void QuantizeDialog::onQuantizeStarted()
{
    m_isQuantizing = true;
    updateButtonStates();
    appendLog(QStringLiteral("量化已启动...\n"));
}

void QuantizeDialog::onQuantizeFinished(bool success, const QString &message)
{
    m_isQuantizing = false;
    updateButtonStates();
    appendLog(QStringLiteral("\n%1\n").arg(QStringLiteral("=").repeated(50)));

    if (success) {
        QString exportedPath = m_quantizeProcess->lastExportedPath();
        appendLog(QStringLiteral("<span style='color: #34D399; font-weight: bold;'>"
                                 "✓ 量化成功: %1</span>\n").arg(exportedPath));
        emit quantizeFinished(exportedPath);
        QMessageBox::information(this, QStringLiteral("量化完成"),
                                 QStringLiteral("量化成功!\n模型路径: %1").arg(exportedPath));
    } else {
        appendLog(QStringLiteral("<span style='color: #F87171; font-weight: bold;'>"
                                 "✗ %1</span>\n").arg(message));
        QMessageBox::warning(this, QStringLiteral("量化失败"), message);
    }
}

void QuantizeDialog::updateButtonStates()
{
    m_startButton->setEnabled(!m_isQuantizing);
    m_stopButton->setEnabled(m_isQuantizing);
    m_browseModelButton->setEnabled(!m_isQuantizing);
    m_browseDatasetButton->setEnabled(!m_isQuantizing);
    m_formatComboBox->setEnabled(!m_isQuantizing);
    m_quantModeComboBox->setEnabled(!m_isQuantizing);
    m_batchSizeSpinBox->setEnabled(!m_isQuantizing);
    mImgSizeSpinBox->setEnabled(!m_isQuantizing);
    m_epochsSpinBox->setEnabled(!m_isQuantizing);
    m_deviceComboBox->setEnabled(!m_isQuantizing);
    m_modelPathEdit->setEnabled(!m_isQuantizing);
    m_datasetPathEdit->setEnabled(!m_isQuantizing);
}

void QuantizeDialog::appendLog(const QString &text)
{
    m_logTextEdit->append(text);
    QTextCursor cursor = m_logTextEdit->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_logTextEdit->setTextCursor(cursor);
}
