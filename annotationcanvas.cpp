#include "annotationcanvas.h"
#include "categorymanager.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOption>
#include <QWheelEvent>

    AnnotationCanvas::AnnotationCanvas(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("annotationCanvas"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(640, 480);
}

void AnnotationCanvas::setImage(const QImage &image)
{
    m_image = image;
    m_isDrawing = false;
    m_zoomFactor = 1.0;
    m_panOffset = QPointF();
    updateDisplayRect();
    update();
}

void AnnotationCanvas::clearImage()
{
    m_image = QImage();
    m_annotations.clear();
    m_detections.clear();
    m_selectedIndex = -1;
    m_isDrawing = false;
    m_imageDisplayRect = QRectF();
    m_zoomFactor = 1.0;
    m_panOffset = QPointF();
    update();
}

void AnnotationCanvas::showDetections(const QList<DetectionBox> &detections)
{
    m_detections = detections;
    update();
}

void AnnotationCanvas::clearDetections()
{
    m_detections.clear();
    update();
}

void AnnotationCanvas::setAnnotations(const AnnotationList &annotations)
{
    m_annotations = annotations;
    m_selectedIndex = -1;
    for (int i = 0; i < m_annotations.size(); ++i) {
        if (m_annotations.at(i).selected) {
            m_selectedIndex = i;
            break;
        }
    }
    syncSelectionFlags();
    update();
}

AnnotationList AnnotationCanvas::annotations() const
{
    return m_annotations;
}

int AnnotationCanvas::selectedIndex() const
{
    return m_selectedIndex;
}

bool AnnotationCanvas::hasImage() const
{
    return !m_image.isNull();
}

void AnnotationCanvas::selectAnnotation(int index)
{
    setSelectedIndex(index);
    update();
}

void AnnotationCanvas::clearSelection()
{
    setSelectedIndex(-1);
    update();
}

void AnnotationCanvas::deleteSelectedAnnotation()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_annotations.size()) {
        return;
    }

    m_annotations.removeAt(m_selectedIndex);
    setSelectedIndex(-1);
    emit annotationsChanged();
    update();
}

void AnnotationCanvas::setActiveClassId(int classId)
{
    m_activeClassId = classId;
}

void AnnotationCanvas::zoomIn()
{
    m_zoomFactor = qMin(m_zoomFactor * 1.25, 10.0);
    update();
}

void AnnotationCanvas::zoomOut()
{
    m_zoomFactor = qMax(m_zoomFactor / 1.25, 0.1);
    update();
}

void AnnotationCanvas::resetView()
{
    m_zoomFactor = 1.0;
    m_panOffset = QPointF();
    update();
}

QSize AnnotationCanvas::sizeHint() const
{
    return QSize(960, 720);
}

void AnnotationCanvas::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    painter.fillRect(rect(), QColor(QStringLiteral("#F5F7FB")));

    QRectF panelRect = rect().adjusted(10, 10, -10, -10);
    painter.setPen(QPen(QColor(QStringLiteral("#D6DCEB")), 1));
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(panelRect, 18, 18);

    if (m_image.isNull()) {
        painter.setPen(QColor(QStringLiteral("#6B7280")));
        QFont titleFont = painter.font();
        titleFont.setPointSize(15);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.drawText(panelRect, Qt::AlignCenter,
                         QStringLiteral("打开图片文件夹后开始标注\n拖拽鼠标绘制矩形框"));
        return;
    }

    // ---- 应用缩放 + 平移变换 ----
    painter.save();
    // 以画布中心为基准进行变换
    const QPointF center = rect().center();
    painter.translate(center + m_panOffset);
    painter.scale(m_zoomFactor, m_zoomFactor);
    painter.translate(-center);

    // 绘制图像（居中）
    painter.drawImage(m_imageDisplayRect, m_image);

    // 绘制标注框
    for (int i = 0; i < m_annotations.size(); ++i) {
        const AnnotationBox &box = m_annotations.at(i);
        const QRectF displayRect = mapImageRectToWidget(box.rect);
        if (!displayRect.isValid() || displayRect.width() < 1 || displayRect.height() < 1) {
            continue;
        }

        const bool selected = (i == m_selectedIndex);
        const QColor strokeColor = selected ? QColor(QStringLiteral("#F59E0B")) : QColor(QStringLiteral("#2563EB"));
        const QColor fillColor = selected ? QColor(245, 158, 11, 38) : QColor(37, 99, 235, 24);

        QPen pen(strokeColor, selected ? 3.0 : 2.0);
        painter.setPen(pen);
        painter.setBrush(fillColor);
        painter.drawRoundedRect(displayRect, 6, 6);

        QRectF labelRect(displayRect.left() + 6, displayRect.top() + 6, 76, 24);
        painter.setPen(Qt::NoPen);
        painter.setBrush(strokeColor);
        painter.drawRoundedRect(labelRect, 8, 8);

        painter.setPen(Qt::white);
        QFont tagFont = painter.font();
        tagFont.setPointSize(9);
        tagFont.setBold(true);
        painter.setFont(tagFont);
        painter.drawText(labelRect, Qt::AlignCenter, CategoryManager::instance().name(box.classId));
    }

    // 绘制预览框
    if (m_isDrawing) {
        QRectF previewRect = mapImageRectToWidget(AnnotationData::normalizedRect(m_drawStartImage, m_drawCurrentImage));
        painter.setPen(QPen(QColor(QStringLiteral("#0EA5E9")), 2, Qt::DashLine));
        painter.setBrush(QColor(14, 165, 233, 26));
        painter.drawRoundedRect(previewRect, 6, 6);
    }

    // 绘制检测结果
    for (const DetectionBox &det : m_detections) {
        QRectF imgRect(det.nx1 / 100.0 * m_image.width(),
                       det.ny1 / 100.0 * m_image.height(),
                       (det.nx2 - det.nx1) / 100.0 * m_image.width(),
                       (det.ny2 - det.ny1) / 100.0 * m_image.height());
        QRectF displayRect = mapImageRectToWidget(imgRect);
        if (!displayRect.isValid() || displayRect.width() < 1 || displayRect.height() < 1)
            continue;

        const QColor strokeColor(245, 158, 11);
        const QColor fillColor(245, 158, 11, 26);

        QPen pen(strokeColor, 2.5);
        painter.setPen(pen);
        painter.setBrush(fillColor);
        painter.drawRoundedRect(displayRect, 6, 6);

        QString labelText = QStringLiteral("%1 %2%").arg(det.className).arg(det.confidence * 100, 0, 'f', 0);
        QRectF labelRect(displayRect.left() + 6, displayRect.top() + 6,
                         labelText.length() * 7.5 + 12, 24);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(245, 158, 11));
        painter.drawRoundedRect(labelRect, 8, 8);

        painter.setPen(Qt::white);
        QFont tagFont = painter.font();
        tagFont.setPointSize(9);
        tagFont.setBold(true);
        painter.setFont(tagFont);
        painter.drawText(labelRect, Qt::AlignCenter, labelText);
    }

    painter.restore();

    // 缩放提示
    if (qAbs(m_zoomFactor - 1.0) > 0.01) {
        painter.setPen(QColor(QStringLiteral("#6B7280")));
        QFont hintFont = painter.font();
        hintFont.setPointSize(9);
        painter.setFont(hintFont);
        painter.drawText(rect().adjusted(10, -28, -10, -10), Qt::AlignRight | Qt::AlignBottom,
                         QStringLiteral("缩放: %1%").arg(qRound(m_zoomFactor * 100)));
    }
}

void AnnotationCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateDisplayRect();
}

void AnnotationCanvas::mousePressEvent(QMouseEvent *event)
{
    // 中键/右键拖拽平移
    if ((event->button() == Qt::MiddleButton) ||
        (event->button() == Qt::RightButton && !m_image.isNull())) {
        m_isPanning = true;
        m_panStart = event->pos();
        m_panOffsetStart = m_panOffset;
        setCursor(Qt::SizeAllCursor);
        event->accept();
        return;
    }

    if (event->button() != Qt::LeftButton || m_image.isNull()) {
        QWidget::mousePressEvent(event);
        return;
    }

    setFocus(Qt::MouseFocusReason);
    const int hitIndex = hitTest(event->pos());
    if (hitIndex >= 0) {
        setSelectedIndex(hitIndex);
        update();
        return;
    }

    if (!m_imageDisplayRect.contains(event->pos())) {
        clearSelection();
        QWidget::mousePressEvent(event);
        return;
    }

    bool ok = false;
    const QPointF imagePos = mapWidgetToImage(event->pos(), &ok);
    if (!ok) {
        QWidget::mousePressEvent(event);
        return;
    }

    clearSelection();
    m_isDrawing = true;
    m_drawStartImage = imagePos;
    m_drawCurrentImage = imagePos;
    update();
}

void AnnotationCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_isPanning) {
        m_panOffset = m_panOffsetStart + (event->pos() - m_panStart);
        update();
        return;
    }

    if (!m_isDrawing) {
        QWidget::mouseMoveEvent(event);
        return;
    }

    bool ok = false;
    const QPointF imagePos = mapWidgetToImage(event->pos(), &ok);
    if (!ok) {
        return;
    }

    m_drawCurrentImage = imagePos;
    update();
}

void AnnotationCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_isPanning) {
        m_isPanning = false;
        setCursor(Qt::ArrowCursor);
        event->accept();
        return;
    }

    if (!m_isDrawing || event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }

    m_isDrawing = false;

    bool ok = false;
    const QPointF imagePos = mapWidgetToImage(event->pos(), &ok);
    if (ok) {
        m_drawCurrentImage = imagePos;
    }

    AnnotationBox box;
    box.classId = m_activeClassId;
    box.rect = AnnotationData::clampRect(AnnotationData::normalizedRect(m_drawStartImage, m_drawCurrentImage), m_image.size());
    box.selected = false;

    if (AnnotationData::isValidRect(box.rect, m_image.size())) {
        m_annotations.append(box);
        setSelectedIndex(m_annotations.size() - 1);
        emit annotationsChanged();
    }

    update();
}

void AnnotationCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        deleteSelectedAnnotation();
        event->accept();
        return;
    }

    QWidget::keyPressEvent(event);
}

void AnnotationCanvas::wheelEvent(QWheelEvent *event)
{
    if (m_image.isNull()) {
        QWidget::wheelEvent(event);
        return;
    }

    const QPointF delta = event->angleDelta();
    if (!delta.isNull()) {
        if (delta.y() > 0) {
            zoomIn();
        } else {
            zoomOut();
        }
        event->accept();
    }
}

void AnnotationCanvas::updateDisplayRect()
{
    if (m_image.isNull()) {
        m_imageDisplayRect = QRectF();
        return;
    }

    const QRectF contentRect = rect().adjusted(24, 24, -24, -24);
    const QSizeF imageSize = m_image.size();
    const double widthScale = contentRect.width() / imageSize.width();
    const double heightScale = contentRect.height() / imageSize.height();
    const double scale = qMin(widthScale, heightScale);

    const QSizeF scaledSize(imageSize.width() * scale, imageSize.height() * scale);
    const QPointF topLeft(contentRect.left() + (contentRect.width() - scaledSize.width()) / 2.0,
                          contentRect.top() + (contentRect.height() - scaledSize.height()) / 2.0);

    m_imageDisplayRect = QRectF(topLeft, scaledSize);
}

void AnnotationCanvas::setSelectedIndex(int index)
{
    const int nextIndex = (index >= 0 && index < m_annotations.size()) ? index : -1;
    if (m_selectedIndex == nextIndex) {
        syncSelectionFlags();
        return;
    }

    m_selectedIndex = nextIndex;
    syncSelectionFlags();
    emit selectionChanged(m_selectedIndex);
}

void AnnotationCanvas::syncSelectionFlags()
{
    for (int i = 0; i < m_annotations.size(); ++i) {
        m_annotations[i].selected = (i == m_selectedIndex);
    }
}

int AnnotationCanvas::hitTest(const QPoint &point) const
{
    // 不对缩放/平移做复杂变换，hitTest 只针对原始 displayRect
    for (int i = m_annotations.size() - 1; i >= 0; --i) {
        const QRectF rect = mapImageRectToWidget(m_annotations.at(i).rect);
        if (rect.contains(point)) {
            return i;
        }
    }

    return -1;
}

QPointF AnnotationCanvas::mapWidgetToImage(const QPoint &point, bool *ok) const
{
    if (ok) {
        *ok = false;
    }

    if (m_image.isNull() || !m_imageDisplayRect.isValid()) {
        return {};
    }

    if (!m_imageDisplayRect.contains(point)) {
        return {};
    }

    const qreal xRatio = (point.x() - m_imageDisplayRect.left()) / m_imageDisplayRect.width();
    const qreal yRatio = (point.y() - m_imageDisplayRect.top()) / m_imageDisplayRect.height();

    if (ok) {
        *ok = true;
    }

    return QPointF(xRatio * m_image.width(), yRatio * m_image.height());
}

QPointF AnnotationCanvas::mapImageToWidget(const QPointF &point) const
{
    if (m_image.isNull() || !m_imageDisplayRect.isValid()) {
        return {};
    }

    const qreal x = m_imageDisplayRect.left() + point.x() / m_image.width() * m_imageDisplayRect.width();
    const qreal y = m_imageDisplayRect.top() + point.y() / m_image.height() * m_imageDisplayRect.height();
    return QPointF(x, y);
}

QRectF AnnotationCanvas::mapImageRectToWidget(const QRectF &rect) const
{
    const QPointF topLeft = mapImageToWidget(rect.topLeft());
    const QPointF bottomRight = mapImageToWidget(rect.bottomRight());
    return QRectF(topLeft, bottomRight).normalized();
}