#ifndef INFERENCEPROCESS_H
#define INFERENCEPROCESS_H

#include <QObject>
#include <QProcess>
#include <QString>

class InferenceProcess : public QObject
{
    Q_OBJECT

public:
    explicit InferenceProcess(QObject *parent = nullptr);
    ~InferenceProcess();

    struct InferenceParams {
        QString modelPath;
        QString imagePath;
        float confidence = 0.25f;
        float iou = 0.45f;
        int imgSize = 640;
        QString device = QStringLiteral("0");
    };

    bool startInference(const InferenceParams &params);
    void stopInference();
    bool isRunning() const;

signals:
    void outputReceived(const QString &text);
    void inferenceFinished(bool success, const QString &message);

private slots:
    void onReadyReadStandardOutput();
    void onReadyReadStandardError();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    QString findPythonExecutable() const;

    QProcess *m_process = nullptr;
    bool m_isRunning = false;
};

#endif // INFERENCEPROCESS_H
