#ifndef INFERENCEDIALOG_H
#define INFERENCEDIALOG_H

#include <QDialog>
#include <QWidget>
#include <QString>

#include "annotationcanvas.h"
#include "inferenceprocess.h"

class QLabel;
class QLineEdit;
class QDoubleSpinBox;
class QSpinBox;
class QComboBox;
class QTextEdit;
class QGroupBox;
class QVBoxLayout;

class InferenceDialog : public QDialog
{
    Q_OBJECT

public:
    explicit InferenceDialog(QWidget *parent = nullptr);
    ~InferenceDialog();

    // 设置预填的模型路径 (从量化对话框传来)
    void setPreSelectedModel(const QString &modelPath);

signals:
    void detectionsReady(const QList<DetectionBox> &detections,
                         const QString &imagePath,
                         const QString &modelPath);

private slots:
    void onSelectModel();
    void onSelectImage();
    void onStartInference();
    void onOutputReceived(const QString &text);
    void onInferenceFinished(bool success, const QString &message);

private:
    void setupUi();
    void updateButtonStates();
    void appendLog(const QString &text);
    void parseJsonResult(const QString &jsonText);
    QString findDefaultModel();

    InferenceProcess *m_inferenceProcess = nullptr;

    QLabel *m_modelPathLabel = nullptr;
    QLineEdit *m_modelPathEdit = nullptr;
    QPushButton *m_browseModelButton = nullptr;

    QLabel *m_imagePathLabel = nullptr;
    QLineEdit *m_imagePathEdit = nullptr;
    QPushButton *m_browseImageButton = nullptr;

    QDoubleSpinBox *m_confSpinBox = nullptr;
    QDoubleSpinBox *m_iouSpinBox = nullptr;
    QSpinBox *m_imgSizeSpinBox = nullptr;
    QComboBox *m_deviceComboBox = nullptr;

    QTextEdit *m_logTextEdit = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_closeButton = nullptr;

    QGroupBox *m_resultGroup = nullptr;
    QVBoxLayout *m_resultLayout = nullptr;
    QLabel *m_resultInfoLabel = nullptr;

    QString m_lastJsonResult;
    InferenceProcess::InferenceParams m_lastParams;
    bool m_lastInferenceSuccess = false;
    int m_lastDetectionCount = 0;
    double m_lastAvgConfidence = 0.0;
    double m_lastInferenceTimeMs = 0.0;
};

#endif // INFERENCEDIALOG_H