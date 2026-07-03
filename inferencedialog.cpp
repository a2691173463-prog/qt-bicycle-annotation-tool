#include "inferencedialog.h"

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
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QTextCursor>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>

#include "inferenceprocess.h"
#include "statisticsmanager.h"

InferenceDialog::InferenceDialog(QWidget *parent)
    : QDialog(parent)
    , m_inferenceProcess(new InferenceProcess(this))
{
    setWindowTitle(QStringLiteral("模型推理"));
    setMinimumSize(700, 600);
    resize(800, 650);

    setupUi();

    connect(m_inferenceProcess, &InferenceProcess::outputReceived,
            this, &InferenceDialog::onOutputReceived);
    connect(m_inferenceProcess, &InferenceProcess::inferenceFinished,
            this, &InferenceDialog::onInferenceFinished);

    // 填充默认模型路径
    QString defaultModel = findDefaultModel();
    if (!defaultModel.isEmpty())
        m_modelPathEdit->setText(defaultModel);

    updateButtonStates();
}

InferenceDialog::~InferenceDialog() {}

QString InferenceDialog::findDefaultModel()
{
    // 按优先级查找量化后的模型
    QStringList candidates = {
        "runs/detect/train/weights/best.engine",
        "runs/detect/train/weights/best.torchscript",
        "runs/detect/train/weights/best.onnx",
        "runs/train/bicycle_model/weights/best.pt",
    };
    for (const QString &c : candidates) {
        QFileInfo fi(c);
        if (fi.exists()) return fi.absoluteFilePath();
    }
    return QString();
}

void InferenceDialog::setPreSelectedModel(const QString &modelPath)
{
    if (!modelPath.isEmpty())
        m_modelPathEdit->setText(modelPath);
}

void InferenceDialog::setupUi()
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
    m_modelPathEdit->setPlaceholderText(QStringLiteral("选择量化后的模型文件 (.engine / .onnx / .pt)"));
    m_modelPathEdit->setReadOnly(true);

    m_browseModelButton = new QPushButton(QStringLiteral("浏览..."), this);
    connect(m_browseModelButton, &QPushButton::clicked,
            this, &InferenceDialog::onSelectModel);

    modelLayout->addWidget(m_modelPathLabel);
    modelLayout->addWidget(m_modelPathEdit, 1);
    modelLayout->addWidget(m_browseModelButton);

    // ---- 图片选择 ----
    auto *imageGroup = new QGroupBox(QStringLiteral("待检测图片"), this);
    auto *imageLayout = new QHBoxLayout(imageGroup);
    imageLayout->setSpacing(12);

    m_imagePathLabel = new QLabel(QStringLiteral("图片路径:"), this);
    m_imagePathEdit = new QLineEdit(this);
    m_imagePathEdit->setPlaceholderText(QStringLiteral("选择需要检测的图片"));
    m_imagePathEdit->setReadOnly(true);

    m_browseImageButton = new QPushButton(QStringLiteral("浏览..."), this);
    connect(m_browseImageButton, &QPushButton::clicked,
            this, &InferenceDialog::onSelectImage);

    imageLayout->addWidget(m_imagePathLabel);
    imageLayout->addWidget(m_imagePathEdit, 1);
    imageLayout->addWidget(m_browseImageButton);

    // ---- 推理参数 ----
    auto *paramGroup = new QGroupBox(QStringLiteral("推理参数"), this);
    auto *paramLayout = new QFormLayout(paramGroup);
    paramLayout->setSpacing(12);
    paramLayout->setLabelAlignment(Qt::AlignLeft);

    m_confSpinBox = new QDoubleSpinBox(this);
    m_confSpinBox->setRange(0.01, 1.0);
    m_confSpinBox->setValue(0.25);
    m_confSpinBox->setDecimals(2);
    m_confSpinBox->setSingleStep(0.05);

    m_iouSpinBox = new QDoubleSpinBox(this);
    m_iouSpinBox->setRange(0.01, 1.0);
    m_iouSpinBox->setValue(0.45);
    m_iouSpinBox->setDecimals(2);
    m_iouSpinBox->setSingleStep(0.05);

    m_imgSizeSpinBox = new QSpinBox(this);
    m_imgSizeSpinBox->setRange(320, 1280);
    m_imgSizeSpinBox->setValue(640);
    m_imgSizeSpinBox->setSingleStep(32);
    m_imgSizeSpinBox->setSuffix(QStringLiteral(" px"));

    m_deviceComboBox = new QComboBox(this);
    m_deviceComboBox->addItems({QStringLiteral("0 (GPU)"), QStringLiteral("cpu")});

    paramLayout->addRow(QStringLiteral("置信度阈值:"), m_confSpinBox);
    paramLayout->addRow(QStringLiteral("IoU 阈值:"), m_iouSpinBox);
    paramLayout->addRow(QStringLiteral("图片尺寸:"), m_imgSizeSpinBox);
    paramLayout->addRow(QStringLiteral("运行设备:"), m_deviceComboBox);

    // ---- 结果展示 ----
    m_resultGroup = new QGroupBox(QStringLiteral("检测结果"), this);
    auto *resultVLayout = new QVBoxLayout(m_resultGroup);
    resultVLayout->setSpacing(8);

    m_resultInfoLabel = new QLabel(QStringLiteral("尚未执行推理"), this);
    m_resultInfoLabel->setStyleSheet(
        QStringLiteral("QLabel { color: #6B7280; font-size: 13px; }"));

    m_resultLayout = new QVBoxLayout();
    m_resultLayout->setSpacing(6);

    resultVLayout->addWidget(m_resultInfoLabel);
    resultVLayout->addLayout(m_resultLayout, 1);

    // ---- 日志 ----
    auto *logGroup = new QGroupBox(QStringLiteral("推理日志"), this);
    auto *logLayout = new QVBoxLayout(logGroup);
    logLayout->setSpacing(8);

    m_logTextEdit = new QTextEdit(this);
    m_logTextEdit->setReadOnly(true);
    m_logTextEdit->setPlaceholderText(QStringLiteral("推理日志将在此显示..."));
    m_logTextEdit->setMaximumHeight(140);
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

    m_startButton = new QPushButton(QStringLiteral("开始推理"), this);
    m_startButton->setMinimumHeight(40);
    m_startButton->setStyleSheet(QStringLiteral(R"(
        QPushButton {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #34D399);
            color: white; border: none; border-radius: 10px; padding: 10px 24px; font-size: 15px; font-weight: 600;
        }
        QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #059669, stop:1 #10B981); }
        QPushButton:disabled { background: #9CA3AF; }
    )"));

    m_closeButton = new QPushButton(QStringLiteral("关闭"), this);
    m_closeButton->setMinimumHeight(40);
    m_closeButton->setStyleSheet(QStringLiteral(R"(
        QPushButton {
            background: #E5E7EB; color: #374151; border: none; border-radius: 10px;
            padding: 10px 24px; font-size: 15px; font-weight: 600;
        }
        QPushButton:hover { background: #D1D5DB; }
    )"));

    connect(m_startButton, &QPushButton::clicked,
            this, &InferenceDialog::onStartInference);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);

    buttonLayout->addWidget(m_startButton);
    buttonLayout->addWidget(m_closeButton);

    mainLayout->addWidget(modelGroup);
    mainLayout->addWidget(imageGroup);
    mainLayout->addWidget(paramGroup);
    mainLayout->addWidget(m_resultGroup, 1);
    mainLayout->addWidget(logGroup);
    mainLayout->addLayout(buttonLayout);

    setStyleSheet(QStringLiteral("QDialog { background: #F5F7FB; }"));
}

void InferenceDialog::onSelectModel()
{
    QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择推理模型"),
        QString(), QStringLiteral("模型文件 (*.pt *.engine *.onnx *.torchscript);;所有文件 (*)"));
    if (!path.isEmpty())
        m_modelPathEdit->setText(path);
}

void InferenceDialog::onSelectImage()
{
    QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择图片"),
        QString(), QStringLiteral("图片文件 (*.jpg *.jpeg *.png *.bmp);;所有文件 (*)"));
    if (!path.isEmpty())
        m_imagePathEdit->setText(path);
}

void InferenceDialog::onStartInference()
{
    QString modelPath = m_modelPathEdit->text().trimmed();
    QString imagePath = m_imagePathEdit->text().trimmed();

    if (modelPath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("请先选择模型文件!"));
        return;
    }
    if (imagePath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("请先选择图片!"));
        return;
    }

    if (!QFileInfo(modelPath).exists()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("模型文件不存在: %1").arg(modelPath));
        return;
    }
    if (!QFileInfo(imagePath).exists()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("图片不存在: %1").arg(imagePath));
        return;
    }

    QString deviceStr = (m_deviceComboBox->currentIndex() == 0) ? "0" : "cpu";

    InferenceProcess::InferenceParams params;
    params.modelPath = modelPath;
    params.imagePath = imagePath;
    params.confidence = m_confSpinBox->value();
    params.iou = m_iouSpinBox->value();
    params.imgSize = m_imgSizeSpinBox->value();
    params.device = deviceStr;

    m_lastParams = params;
    m_lastInferenceSuccess = false;

    m_logTextEdit->clear();
    appendLog(QStringLiteral("开始推理...\n"));

    m_inferenceProcess->startInference(params);
}

void InferenceDialog::onOutputReceived(const QString &text)
{
    // 尝试解析 JSON 行
    parseJsonResult(text);
    appendLog(text);
}

void InferenceDialog::onInferenceFinished(bool success, const QString &message)
{
    appendLog(QStringLiteral("\n%1\n").arg(QStringLiteral("=").repeated(50)));
    if (success) {
        appendLog(QStringLiteral("<span style='color: #34D399; font-weight: bold;'>"
                                 "✓ %1</span>\n").arg(message));
    } else {
        appendLog(QStringLiteral("<span style='color: #F87171; font-weight: bold;'>"
                                 "✗ %1</span>\n").arg(message));
    }
    updateButtonStates();
}

void InferenceDialog::parseJsonResult(const QString &text)
{
    // infer_yolo.py 输出 JSON 到 stdout，逐行解析
    QString trimmed = text.trimmed();
    if (!trimmed.startsWith("{")) return;

    // 找到第一个 { 到最后一个 } 的范围
    int start = text.indexOf("{");
    int end = text.lastIndexOf("}");
    if (start == -1 || end == -1 || end <= start) return;

    QString jsonStr = text.mid(start, end - start + 1);
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) return;

    QJsonObject root = doc.object();
    if (!root.value("success").toBool()) return;

    QJsonArray detections = root.value("detections").toArray();
    QList<DetectionBox> boxes;

    for (const QJsonValue &val : detections) {
        QJsonObject obj = val.toObject();
        DetectionBox box;
        box.classId = obj.value("class_id").toInt();
        box.className = obj.value("class_name").toString();
        box.confidence = obj.value("confidence").toDouble();

        QJsonObject bbox = obj.value("bbox").toObject();
        box.x1 = bbox.value("x1").toDouble();
        box.y1 = bbox.value("y1").toDouble();
        box.x2 = bbox.value("x2").toDouble();
        box.y2 = bbox.value("y2").toDouble();

        QJsonObject bboxAbs = obj.value("bbox_abs").toObject();
        box.nx1 = bboxAbs.value("x1").toDouble();
        box.ny1 = bboxAbs.value("y1").toDouble();
        box.nx2 = bboxAbs.value("x2").toDouble();
        box.ny2 = bboxAbs.value("y2").toDouble();

        boxes.append(box);
    }

    // 更新结果展示
    int count = boxes.size();
    m_resultInfoLabel->setText(
        QStringLiteral("检测到 %1 个目标 (耗时 %2 ms)").arg(
            count).arg(root.value("inference_time_ms").toDouble(), 0, 'f', 1));
    m_resultInfoLabel->setStyleSheet(
        QStringLiteral("QLabel { color: %1; font-size: 14px; font-weight: bold; }")
            .arg(count > 0 ? "#10B981" : "#6B7280"));

    // 保存统计到数据库
    m_lastDetectionCount = count;
    m_lastAvgConfidence = root.value("avg_confidence").toDouble(0.0);
    m_lastInferenceTimeMs = root.value("inference_time_ms").toDouble(0.0);
    m_lastInferenceSuccess = root.value("success").toBool();

    InferenceRecord record;
    record.modelPath = m_lastParams.modelPath;
    record.imagePath = m_lastParams.imagePath;
    record.detectionCount = m_lastDetectionCount;
    record.avgConfidence = m_lastAvgConfidence;
    record.inferenceTimeMs = m_lastInferenceTimeMs;
    record.confThreshold = m_lastParams.confidence;
    record.iouThreshold = m_lastParams.iou;
    record.status = m_lastInferenceSuccess ? QStringLiteral("success") : QStringLiteral("failed");
    record.createdAt = QDateTime::currentDateTime().toString(Qt::ISODate);
    StatisticsManager::instance().addInferenceRecord(record);

    // 清空旧结果，添加新标签
    QLayoutItem *item;
    while ((item = m_resultLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }

    for (const DetectionBox &b : boxes) {
        auto *label = new QLabel(
            QStringLiteral("bicycle %1%  [x1=%2, y1=%3, x2=%4, y2=%5]").arg(
                b.confidence * 100, 0, 'f', 1).arg(b.x1, 0, 'f', 0).arg(b.y1, 0, 'f', 0).arg(b.x2, 0, 'f', 0).arg(b.y2, 0, 'f', 0),
            this);
        label->setStyleSheet(
            QStringLiteral("QLabel { background: #ECFDF5; color: #065F46; "
                            "border: 1px solid #A7F3D0; border-radius: 6px; "
                            "padding: 6px 10px; font-size: 12px; }"));
        m_resultLayout->addWidget(label);
    }

    // 发送信号给画布显示
    if (!boxes.isEmpty()) {
        emit detectionsReady(boxes, m_imagePathEdit->text().trimmed(),
                             m_modelPathEdit->text().trimmed());
    }
}

void InferenceDialog::updateButtonStates()
{
    bool running = m_inferenceProcess->isRunning();
    m_startButton->setEnabled(!running);
    m_browseModelButton->setEnabled(!running);
    m_browseImageButton->setEnabled(!running);
    m_confSpinBox->setEnabled(!running);
    m_iouSpinBox->setEnabled(!running);
    m_imgSizeSpinBox->setEnabled(!running);
    m_deviceComboBox->setEnabled(!running);
}

void InferenceDialog::appendLog(const QString &text)
{
    m_logTextEdit->append(text);
    QTextCursor cursor = m_logTextEdit->textCursor();
    cursor.movePosition(QTextCursor::End);
    m_logTextEdit->setTextCursor(cursor);
}
