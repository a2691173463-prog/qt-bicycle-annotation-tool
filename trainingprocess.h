#ifndef TRAININGPROCESS_H
#define TRAININGPROCESS_H

#include <QObject>
#include <QProcess>
#include <QString>
#include <QJsonObject>

class TrainingProcess : public QObject
{
    Q_OBJECT

public:
    explicit TrainingProcess(QObject *parent = nullptr);
    ~TrainingProcess();

    // 训练参数
    struct TrainingParams {
        QString dataDirectory;
        int epochs = 30;
        int batchSize = 16;
        double learningRate = 0.001;
        double valRatio = 0.2;
        int imageSize = 640;
        QString device = QStringLiteral("auto");
    };

    bool startTraining(const TrainingParams &params);
    void stopTraining();
    bool isRunning() const;

signals:
    void outputReceived(const QString &text);
    void errorReceived(const QString &text);
    void trainingStarted();
    void trainingFinished(bool success, const QString &message);
    void trainingStatsReady(const QJsonObject &stats);

private slots:
    void onReadyReadStandardOutput();
    void onReadyReadStandardError();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    QString findPythonExecutable() const;

    QProcess *m_process = nullptr;
    bool m_isRunning = false;
    QString m_stdoutBuffer;
};

#endif // TRAININGPROCESS_H
