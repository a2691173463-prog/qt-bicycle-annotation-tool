#ifndef ANNOTATIONCANVAS_H
#define ANNOTATIONCANVAS_H

#include <QImage>
#include <QWidget>
#include <QList>
#include <QDataStream>

#include "annotationdata.h"

struct DetectionBox {
    int classId = 0;
    QString className;
    float confidence = 0.0f;
    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
    float nx1 = 0.0f, ny1 = 0.0f, nx2 = 0.0f, ny2 = 0.0f;
};

// QDataStream operators for Qt Metatype system (required for QList<DetectionBox> in signals)
inline QDataStream &operator<<(QDataStream &out, const DetectionBox &box) {
    out << box.classId << box.className << box.confidence
        << box.x1 << box.y1 << box.x2 << box.y2
        << box.nx1 << box.ny1 << box.nx2 << box.ny2;
    return out;
}

inline QDataStream &operator>>(QDataStream &in, DetectionBox &box) {
    in >> box.classId >> box.className >> box.confidence
       >> box.x1 >> box.y1 >> box.x2 >> box.y2
       >> box.nx1 >> box.ny1 >> box.nx2 >> box.ny2;
    return in;
}

Q_DECLARE_METATYPE(DetectionBox)
Q_DECLARE_METATYPE(QList<DetectionBox>)

class AnnotationCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit AnnotationCanvas(QWidget *parent = nullptr);

    void setImage(const QImage &image);
    void clearImage();
    void setAnnotations(const AnnotationList &annotations);
    AnnotationList annotations() const;
    int selectedIndex() const;
    bool hasImage() const;

    void selectAnnotation(int index);
    void clearSelection();
    void deleteSelectedAnnotation();
    void setActiveClassId(int classId);

    // 检测结果显示 (推理结果叠加)
    void showDetections(const QList<DetectionBox> &detections);
    void clearDetections();

    // 缩放/平移
    void zoomIn();
    void zoomOut();
    void resetView();

    QSize sizeHint() const override;

signals:
    void annotationsChanged();
    void selectionChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void updateDisplayRect();
    void setSelectedIndex(int index);
    void syncSelectionFlags();
    int hitTest(const QPoint &point) const;
    QPointF mapWidgetToImage(const QPoint &point, bool *ok = nullptr) const;
    QPointF mapImageToWidget(const QPointF &point) const;
    QRectF mapImageRectToWidget(const QRectF &rect) const;

    QImage m_image;
    AnnotationList m_annotations;
    QRectF m_imageDisplayRect;
    int m_selectedIndex = -1;
    int m_activeClassId = 0;
    bool m_isDrawing = false;
    QPointF m_drawStartImage;
    QPointF m_drawCurrentImage;

    // 缩放/平移
    qreal m_zoomFactor = 1.0;
    QPointF m_panOffset;   // widget 像素偏移
    bool m_isPanning = false;
    QPoint m_panStart;
    QPointF m_panOffsetStart;

    // 推理检测结果 (叠加显示，与标注框分开)
    QList<DetectionBox> m_detections;
};

#endif // ANNOTATIONCANVAS_H
