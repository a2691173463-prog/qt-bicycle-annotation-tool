#include "annotationdata.h"
#include "categorymanager.h"

#include <QRegularExpression>
#include <QStringList>

namespace
{
constexpr double kNormalizedMin = 1e-6;
}

QRectF AnnotationData::normalizedRect(const QPointF &first, const QPointF &second)
{
    const qreal left = qMin(first.x(), second.x());
    const qreal right = qMax(first.x(), second.x());
    const qreal top = qMin(first.y(), second.y());
    const qreal bottom = qMax(first.y(), second.y());
    return QRectF(QPointF(left, top), QPointF(right, bottom)).normalized();
}

QRectF AnnotationData::clampRect(const QRectF &rect, const QSize &imageSize)
{
    if (imageSize.isEmpty()) {
        return {};
    }

    QRectF normalized = rect.normalized();
    const qreal maxX = qMax(0, imageSize.width() - 1);
    const qreal maxY = qMax(0, imageSize.height() - 1);

    const qreal left = qBound(0.0, normalized.left(), maxX);
    const qreal top = qBound(0.0, normalized.top(), maxY);
    const qreal right = qBound(0.0, normalized.right(), static_cast<qreal>(imageSize.width()));
    const qreal bottom = qBound(0.0, normalized.bottom(), static_cast<qreal>(imageSize.height()));

    return QRectF(QPointF(left, top), QPointF(right, bottom)).normalized();
}

bool AnnotationData::isValidRect(const QRectF &rect, const QSize &imageSize, double minSize)
{
    if (imageSize.isEmpty()) {
        return false;
    }

    const QRectF bounded = clampRect(rect, imageSize);
    return bounded.width() >= minSize && bounded.height() >= minSize;
}

QString AnnotationData::toYoloLine(const AnnotationBox &box, const QSize &imageSize)
{
    if (imageSize.isEmpty()) {
        return {};
    }

    const QRectF bounded = clampRect(box.rect, imageSize);
    if (!isValidRect(bounded, imageSize)) {
        return {};
    }

    const double imageWidth = static_cast<double>(imageSize.width());
    const double imageHeight = static_cast<double>(imageSize.height());
    const double xCenter = (bounded.left() + bounded.width() / 2.0) / imageWidth;
    const double yCenter = (bounded.top() + bounded.height() / 2.0) / imageHeight;
    const double width = bounded.width() / imageWidth;
    const double height = bounded.height() / imageHeight;

    return QStringLiteral("%1 %2 %3 %4 %5")
        .arg(box.classId)
        .arg(xCenter, 0, 'f', 6)
        .arg(yCenter, 0, 'f', 6)
        .arg(width, 0, 'f', 6)
        .arg(height, 0, 'f', 6);
}

bool AnnotationData::fromYoloLine(const QString &line, const QSize &imageSize, AnnotationBox &outBox, QString *errorMessage)
{
    if (imageSize.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("图像尺寸无效");
        }
        return false;
    }

    const QStringList parts = line.trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (parts.size() != 5) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("字段数不是 5 列");
        }
        return false;
    }

    bool okClass = false;
    bool okX = false;
    bool okY = false;
    bool okW = false;
    bool okH = false;

    const int classId = parts.at(0).toInt(&okClass);
    const double xCenter = parts.at(1).toDouble(&okX);
    const double yCenter = parts.at(2).toDouble(&okY);
    const double width = parts.at(3).toDouble(&okW);
    const double height = parts.at(4).toDouble(&okH);

    if (!(okClass && okX && okY && okW && okH)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("存在无法解析的数值");
        }
        return false;
    }

    if (width <= kNormalizedMin || height <= kNormalizedMin) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("宽高必须大于 0");
        }
        return false;
    }

    const double imageWidth = static_cast<double>(imageSize.width());
    const double imageHeight = static_cast<double>(imageSize.height());

    const double boxWidth = width * imageWidth;
    const double boxHeight = height * imageHeight;
    const double left = xCenter * imageWidth - boxWidth / 2.0;
    const double top = yCenter * imageHeight - boxHeight / 2.0;

    AnnotationBox box;
    box.classId = classId;
    box.rect = clampRect(QRectF(left, top, boxWidth, boxHeight), imageSize);
    box.selected = false;

    if (!isValidRect(box.rect, imageSize)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("转换后的矩形框无效");
        }
        return false;
    }

    outBox = box;
    return true;
}

QString AnnotationData::annotationSummary(const AnnotationBox &box, int index)
{
    const QRectF rect = box.rect.normalized();
    const QString className = CategoryManager::instance().name(box.classId);
    return QStringLiteral("框 %1  |  %2(%3)  |  x=%4 y=%5 w=%6 h=%7")
        .arg(index + 1)
        .arg(className)
        .arg(box.classId)
        .arg(qRound(rect.x()))
        .arg(qRound(rect.y()))
        .arg(qRound(rect.width()))
        .arg(qRound(rect.height()));
}
