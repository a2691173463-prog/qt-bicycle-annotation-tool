#include "trainingprocess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

TrainingProcess::TrainingProcess(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::readyReadStandardOutput, this, &TrainingProcess::onReadyReadStandardOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &TrainingProcess::onReadyReadStandardError);

    // Qt 6 修复：直接连接 finished 信号
    connect(m_process, &QProcess::finished, this, &TrainingProcess::onProcessFinished);
}

TrainingProcess::~TrainingProcess()
{
    stopTraining();
}

QString TrainingProcess::findPythonExecutable() const
{
    QString userName = qgetenv("USERNAME");
    if (userName.isEmpty()) userName = QDir::home().dirName();

    // 修改点：将第一项改为你的新环境 homework 的路径
    QStringList possiblePaths = {
        "D:/Anaconda/envs/homework/python.exe",  // 新环境路径
        QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/../python_env/Scripts/python.exe"),
        "python",
        "python3",
        "C:/Users/" + userName + "/anaconda3/python.exe",
        "C:/Users/" + userName + "/miniconda3/python.exe"
    };

    for (const QString &path : possiblePaths) {
        QFileInfo fi(path);
        if (fi.exists() && fi.isExecutable()) return path;
    }

    // 从环境变量搜索
    QString pathEnv = QProcessEnvironment::systemEnvironment().value("PATH");
    QStringList paths = pathEnv.split(QDir::listSeparator());
    for (const QString &p : paths) {
        QString full = QDir::toNativeSeparators(p + "/python.exe");
        if (QFileInfo::exists(full)) return full;
    }

    return "python";
}

bool TrainingProcess::startTraining(const TrainingParams &params)
{
    if (m_isRunning) return false;

    // 清空上次缓冲
    m_stdoutBuffer.clear();

    // 检查数据集目录是否存在
    QDir dataDir(params.dataDirectory);
    if (!dataDir.exists()) {
        emit errorReceived(QStringLiteral("数据集目录不存在: %1").arg(params.dataDirectory));
        return false;
    }

    // 获取 Python 路径并记录到日志
    QString pythonPath = findPythonExecutable();
    emit outputReceived(QStringLiteral("使用 Python: %1\n").arg(pythonPath));

    // 寻找训练脚本 train_yolo.py
    QString scriptPath = QCoreApplication::applicationDirPath() + "/train_yolo.py";
    if (!QFileInfo::exists(scriptPath)) {
        scriptPath = QCoreApplication::applicationDirPath() + "/../train_yolo.py";
    }
    if (!QFileInfo::exists(scriptPath)) {
        scriptPath = "d:/prjQt/task/train_yolo.py"; // 保底路径
    }

    if (!QFileInfo::exists(scriptPath)) {
        emit errorReceived(QStringLiteral("找不到训练脚本 train_yolo.py"));
        return false;
    }

    // 构建命令行参数
    QStringList arguments;
    arguments << QDir::toNativeSeparators(scriptPath);
    arguments << "--data_dir" << QDir::toNativeSeparators(params.dataDirectory);
    arguments << "--epochs" << QString::number(params.epochs);
    arguments << "--batch_size" << QString::number(params.batchSize);
    arguments << "--lr" << QString::number(params.learningRate);
    arguments << "--img_size" << QString::number(params.imageSize);

    arguments << "--device" << params.device;
    arguments << "--val_ratio" << QString::number(params.valRatio);

    // 设置合并输出通道并启动进程
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->start(pythonPath, arguments);

    if (!m_process->waitForStarted(5000)) {
        emit errorReceived(QStringLiteral("无法启动 Python 进程，请检查环境配置。"));
        return false;
    }

    m_isRunning = true;
    emit trainingStarted();
    return true;
}

void TrainingProcess::stopTraining()
{
    if (!m_isRunning) return;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
    m_isRunning = false;
    emit outputReceived(QStringLiteral("\n训练已停止.\n"));
}

bool TrainingProcess::isRunning() const { return m_isRunning; }

void TrainingProcess::onReadyReadStandardOutput()
{
    QByteArray data = m_process->readAllStandardOutput();
    QString text = QString::fromUtf8(data);
    if (!text.isEmpty()) {
        m_stdoutBuffer.append(text);
        emit outputReceived(text);
    }
}

void TrainingProcess::onReadyReadStandardError()
{
    QByteArray data = m_process->readAllStandardError();
    QString text = QString::fromUtf8(data);
    if (!text.isEmpty()) emit errorReceived(text);
}

void TrainingProcess::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    m_isRunning = false;

    // 尝试从缓冲中解析训练统计 JSON
    QJsonObject emptyObj;
    QRegularExpression re(QStringLiteral(R"(\[TRAINING_RESULT\](.+)\[/TRAINING_RESULT\])"));
    QRegularExpressionMatch match = re.match(m_stdoutBuffer);
    if (match.hasMatch()) {
        QString jsonStr = match.captured(1).trimmed();
        QJsonParseError parseErr;
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8(), &parseErr);
        if (parseErr.error == QJsonParseError::NoError) {
            emit trainingStatsReady(doc.object());
        }
    }

    if (exitStatus == QProcess::CrashExit) {
        emit errorReceived(QStringLiteral("\n进程崩溃! (错误代码: %1)\n").arg(exitCode));
        emit trainingFinished(false, QStringLiteral("进程崩溃"));
    } else if (exitCode != 0) {
        emit errorReceived(QStringLiteral("\n训练失败! (错误代码: %1)\n").arg(exitCode));
        emit trainingFinished(false, QStringLiteral("训练失败"));
    } else {
        emit outputReceived(QStringLiteral("\n训练成功完成!\n"));
        emit trainingFinished(true, QStringLiteral("训练成功完成"));
    }
}
