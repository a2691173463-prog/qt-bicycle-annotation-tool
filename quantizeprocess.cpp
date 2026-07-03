#include "quantizeprocess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>

QuantizeProcess::QuantizeProcess(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &QuantizeProcess::onReadyReadStandardOutput);
    connect(m_process, &QProcess::readyReadStandardError,
            this, &QuantizeProcess::onReadyReadStandardError);
    connect(m_process, &QProcess::finished,
            this, &QuantizeProcess::onProcessFinished);
}

QuantizeProcess::~QuantizeProcess()
{
    stopQuantize();
}

QString QuantizeProcess::findPythonExecutable() const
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

bool QuantizeProcess::startQuantize(const QuantizeParams &params)
{
    if (m_isRunning) return false;

    QFileInfo fi(params.modelPath);
    if (!fi.exists()) {
        emit errorReceived(QStringLiteral("模型文件不存在: %1").arg(params.modelPath));
        return false;
    }

    QString pythonPath = findPythonExecutable();
    emit outputReceived(QStringLiteral("使用 Python: %1\n").arg(pythonPath));

    // 查找脚本
    QString scriptPath = QCoreApplication::applicationDirPath() + "/quantize_yolo.py";
    if (!QFileInfo::exists(scriptPath))
        scriptPath = "d:/prjQt/task/quantize_yolo.py";
    if (!QFileInfo::exists(scriptPath)) {
        emit errorReceived(QStringLiteral("找不到量化脚本 quantize_yolo.py"));
        return false;
    }

    QStringList arguments;
    arguments << QDir::toNativeSeparators(scriptPath);
    arguments << "--model" << QDir::toNativeSeparators(params.modelPath);
    arguments << "--format" << params.format;
    arguments << "--quant_mode" << params.quantMode;
    arguments << "--batch_size" << QString::number(params.batchSize);
    arguments << "--img_size" << QString::number(params.imgSize);
    arguments << "--device" << params.device;

    if (!params.dataDirectory.isEmpty())
        arguments << "--data_dir" << QDir::toNativeSeparators(params.dataDirectory);

    if (params.quantMode == "qat")
        arguments << "--qat_epochs" << QString::number(params.qatEpochs);

    m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->start(pythonPath, arguments);

    if (!m_process->waitForStarted(5000)) {
        emit errorReceived(QStringLiteral("无法启动 Python 进程，请检查环境配置。"));
        return false;
    }

    m_isRunning = true;
    emit quantizeStarted();
    return true;
}

void QuantizeProcess::stopQuantize()
{
    if (!m_isRunning) return;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
    m_isRunning = false;
    emit outputReceived(QStringLiteral("\n量化已停止.\n"));
}

bool QuantizeProcess::isRunning() const
{
    return m_isRunning;
}

QString QuantizeProcess::lastExportedPath() const
{
    return m_lastExportedPath;
}

void QuantizeProcess::parseExportPath(const QString &text)
{
    // 从输出中提取导出路径，格式如:
    // "export saved to: runs/detect/train/weights/best_saved_model/"
    QRegularExpression re("export saved to:\\s*(.+)",
                          QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch match = re.match(text);
    if (match.hasMatch()) {
        m_lastExportedPath = match.captured(1).trimmed();
    }

    // 也尝试提取 .engine / .onnx 等具体文件
    QRegularExpression re2("(runs/[^\\s]+\\.(engine|onnx|torchscript|xml))",
                           QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch match2 = re2.match(text);
    if (match2.hasMatch()) {
        m_lastExportedPath = match2.captured(1).trimmed();
    }
}

void QuantizeProcess::onReadyReadStandardOutput()
{
    QByteArray data = m_process->readAllStandardOutput();
    QString text = QString::fromUtf8(data);
    if (!text.isEmpty()) {
        parseExportPath(text);
        emit outputReceived(text);
    }
}

void QuantizeProcess::onReadyReadStandardError()
{
    QByteArray data = m_process->readAllStandardError();
    QString text = QString::fromUtf8(data);
    if (!text.isEmpty()) emit errorReceived(text);
}

void QuantizeProcess::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    m_isRunning = false;
    if (exitStatus == QProcess::CrashExit) {
        emit errorReceived(QStringLiteral("\n进程崩溃! (错误代码: %1)\n").arg(exitCode));
        emit quantizeFinished(false, QStringLiteral("量化进程崩溃"));
    } else if (exitCode != 0) {
        emit errorReceived(QStringLiteral("\n量化失败! (错误代码: %1)\n").arg(exitCode));
        emit quantizeFinished(false, QStringLiteral("量化失败"));
    } else {
        emit outputReceived(QStringLiteral("\n量化成功完成!\n"));
        emit quantizeFinished(true, m_lastExportedPath.isEmpty()
                                      ? QStringLiteral("量化成功")
                                      : m_lastExportedPath);
    }
}
