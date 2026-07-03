#ifndef QUANTIZEPROCESS_H
#define QUANTIZEPROCESS_H

#include <QObject>
#include <QProcess>
#include <QString>

class QuantizeProcess : public QObject
{
    Q_OBJECT

public:
    explicit QuantizeProcess(QObject *parent = nullptr);
    ~QuantizeProcess();

    struct QuantizeParams {
        QString modelPath;
        QString dataDirectory;
        QString format = QStringLiteral("tensorrt");
        QString quantMode = QStringLiteral("fp16");
        int batchSize = 1;
        int imgSize = 640;
        int qatEpochs = 10;
        QString device = QStringLiteral("0");
    };

    bool startQuantize(const QuantizeParams &params);
    void stopQuantize();
    bool isRunning() const;
    QString lastExportedPath() const;

signals:
    void outputReceived(const QString &text);
    void errorReceived(const QString &text);
    void quantizeStarted();
    void quantizeFinished(bool success, const QString &message);

private slots:
    void onReadyReadStandardOutput();
    void onReadyReadStandardError();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    QString findPythonExecutable() const;
    void parseExportPath(const QString &text);

    QProcess *m_process = nullptr;
    bool m_isRunning = false;
    QString m_lastExportedPath;
};

#endif // QUANTIZEPROCESS_H
