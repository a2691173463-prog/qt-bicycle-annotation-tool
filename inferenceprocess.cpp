#include "inferenceprocess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>

InferenceProcess::InferenceProcess(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &InferenceProcess::onReadyReadStandardOutput);
    connect(m_process, &QProcess::readyReadStandardError,
            this, &InferenceProcess::onReadyReadStandardError);
    connect(m_process, &QProcess::finished,
            this, &InferenceProcess::onProcessFinished);
}

InferenceProcess::~InferenceProcess()
{
    stopInference();
}

QString InferenceProcess::findPythonExecutable() const
{
    QString userName = qgetenv("USERNAME");
    if (userName.isEmpty()) userName = QDir::home().dirName();

    QStringList possiblePaths = {
        "D:/Anaconda/envs/homework/python.exe",
        QDir::toNativeSeparators(QCoreApplication::applicationDirPath()
                                 + "/../python_env/Scripts/python.exe"),
        "python",
        "python3",
        "C:/Users/" + userName + "/anaconda3/python.exe",
        "C:/Users/" + userName + "/miniconda3/python.exe"
    };

    for (const QString &path : possiblePaths) {
        QFileInfo fi(path);
        if (fi.exists() && fi.isExecutable()) return path;
    }

    QString pathEnv = QProcessEnvironment::systemEnvironment().value("PATH");
    QStringList paths = pathEnv.split(QDir::listSeparator());
    for (const QString &p : paths) {
        QString full = QDir::toNativeSeparators(p + "/python.exe");
        if (QFileInfo::exists(full)) return full;
    }

    return "python";
}

bool InferenceProcess::startInference(const InferenceParams &params)
{
    if (m_isRunning) return false;

    QFileInfo fi(params.modelPath);
    if (!fi.exists()) {
        emit outputReceived(QStringLiteral("[错误] 模型文件不存在: %1\n").arg(params.modelPath));
        return false;
    }

    QString pythonPath = findPythonExecutable();
    emit outputReceived(QStringLiteral("使用 Python: %1\n").arg(pythonPath));

    // 查找脚本
    QString scriptPath = QCoreApplication::applicationDirPath() + "/infer_yolo.py";
    if (!QFileInfo::exists(scriptPath))
        scriptPath = "d:/prjQt/task/infer_yolo.py";
    if (!QFileInfo::exists(scriptPath)) {
        emit outputReceived(QStringLiteral("[错误] 找不到推理脚本 infer_yolo.py\n"));
        return false;
    }

    QStringList arguments;
    arguments << QDir::toNativeSeparators(scriptPath);
    arguments << "--model" << QDir::toNativeSeparators(params.modelPath);
    arguments << "--image" << QDir::toNativeSeparators(params.imagePath);
    arguments << "--conf" << QString::number(params.confidence);
    arguments << "--iou" << QString::number(params.iou);
    arguments << "--img_size" << QString::number(params.imgSize);
    arguments << "--device" << params.device;

    m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->start(pythonPath, arguments);

    if (!m_process->waitForStarted(5000)) {
        emit outputReceived(QStringLiteral("[错误] 无法启动 Python 进程\n"));
        return false;
    }

    m_isRunning = true;
    return true;
}

void InferenceProcess::stopInference()
{
    if (!m_isRunning) return;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
    m_isRunning = false;
    emit outputReceived(QStringLiteral("\n推理已停止.\n"));
}

bool InferenceProcess::isRunning() const
{
    return m_isRunning;
}

void InferenceProcess::onReadyReadStandardOutput()
{
    QByteArray data = m_process->readAllStandardOutput();
    QString text = QString::fromUtf8(data);
    if (!text.isEmpty()) emit outputReceived(text);
}

void InferenceProcess::onReadyReadStandardError()
{
    QByteArray data = m_process->readAllStandardError();
    QString text = QString::fromUtf8(data);
    if (!text.isEmpty()) emit outputReceived(text);
}

void InferenceProcess::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    m_isRunning = false;
    if (exitStatus == QProcess::CrashExit) {
        emit outputReceived(QStringLiteral("\n进程崩溃! (错误代码: %1)\n").arg(exitCode));
        emit inferenceFinished(false, QStringLiteral("推理进程崩溃"));
    } else if (exitCode != 0) {
        emit outputReceived(QStringLiteral("\n推理失败! (错误代码: %1)\n").arg(exitCode));
        emit inferenceFinished(false, QStringLiteral("推理失败"));
    } else {
        emit outputReceived(QStringLiteral("\n推理成功!\n"));
        emit inferenceFinished(true, QStringLiteral("推理成功"));
    }
}
