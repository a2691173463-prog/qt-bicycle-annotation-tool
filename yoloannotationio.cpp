#include "yoloannotationio.h"

#include <QFile>
#include <QFileInfo>
#include <QTextStream>

AnnotationList YoloAnnotationIo::readAnnotations(const QString &labelPath,
                                                 const QSize &imageSize,
                                                 QStringList *warnings,
                                                 QString *errorMessage)
{
    AnnotationList annotations;

    QFile file(labelPath);
    if (!file.exists()) {
        return annotations;
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法读取标注文件：%1").arg(file.errorString());
        }
        return annotations;
    }

    QTextStream stream(&file);
    int lineNumber = 0;
    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        ++lineNumber;
        if (line.trimmed().isEmpty()) {
            continue;
        }

        AnnotationBox box;
        QString warning;
        if (AnnotationData::fromYoloLine(line, imageSize, box, &warning)) {
            annotations.append(box);
        } else if (warnings) {
            warnings->append(QStringLiteral("第 %1 行已跳过：%2").arg(lineNumber).arg(warning));
        }
    }

    return annotations;
}

bool YoloAnnotationIo::writeAnnotations(const QString &labelPath,
                                        const QSize &imageSize,
                                        const AnnotationList &annotations,
                                        QString *errorMessage)
{
    QFile file(labelPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法写入标注文件：%1").arg(file.errorString());
        }
        return false;
    }

    QTextStream stream(&file);
    for (const AnnotationBox &box : annotations) {
        const QString line = AnnotationData::toYoloLine(box, imageSize);
        if (line.isEmpty()) {
            continue;
        }
        stream << line << '\n';
    }

    stream.flush();
    if (stream.status() != QTextStream::Ok) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("写入标注内容时发生错误");
        }
        return false;
    }

    return true;
}
