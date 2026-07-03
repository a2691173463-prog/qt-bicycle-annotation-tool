#ifndef YOLOANNOTATIONIO_H
#define YOLOANNOTATIONIO_H

#include <QSize>
#include <QString>
#include <QStringList>

#include "annotationdata.h"

class YoloAnnotationIo
{
public:
    static AnnotationList readAnnotations(const QString &labelPath,
                                          const QSize &imageSize,
                                          QStringList *warnings = nullptr,
                                          QString *errorMessage = nullptr);

    static bool writeAnnotations(const QString &labelPath,
                                 const QSize &imageSize,
                                 const AnnotationList &annotations,
                                 QString *errorMessage = nullptr);
};

#endif // YOLOANNOTATIONIO_H
