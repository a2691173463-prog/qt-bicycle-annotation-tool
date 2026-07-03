#ifndef ANNOTATIONDATA_H
#define ANNOTATIONDATA_H

#include <QMetaType>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVector>


struct AnnotationBox
{
    int classId = 0;
    QRectF rect;
    bool selected = false;

    bool operator==(const AnnotationBox &other) const {
        return classId == other.classId && rect == other.rect && selected == other.selected;
    }
};

using AnnotationList = QVector<AnnotationBox>;

Q_DECLARE_METATYPE(AnnotationBox)
Q_DECLARE_METATYPE(AnnotationList)

namespace AnnotationData
{
QRectF normalizedRect(const QPointF &first, const QPointF &second);
QRectF clampRect(const QRectF &rect, const QSize &imageSize);
bool isValidRect(const QRectF &rect, const QSize &imageSize, double minSize = 6.0);
QString toYoloLine(const AnnotationBox &box, const QSize &imageSize);
bool fromYoloLine(const QString &line, const QSize &imageSize, AnnotationBox &outBox, QString *errorMessage = nullptr);
QString annotationSummary(const AnnotationBox &box, int index);
}

#endif // ANNOTATIONDATA_H
