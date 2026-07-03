#ifndef ANNOTATIONVIEWMODEL_H
#define ANNOTATIONVIEWMODEL_H

#include <QObject>
#include <QImage>
#include <QStringList>
#include <QUndoStack>

#include "annotationdata.h"

class AnnotationViewModel : public QObject
{
    Q_OBJECT

public:
    explicit AnnotationViewModel(QObject *parent = nullptr);

    bool openDirectory(const QString &dirPath);
    bool setCurrentIndex(int index);
    bool nextImage();
    bool previousImage();
    bool saveCurrent(QString *errorMessage = nullptr);

    void setCurrentAnnotations(const AnnotationList &annotations);
    void setCurrentAnnotationsDirect(const AnnotationList &annotations);

    QString currentDirectory() const;
    QStringList imagePaths() const;
    QStringList imageFileNames() const;
    int currentIndex() const;
    int imageCount() const;
    QString currentImagePath() const;
    QString currentImageName() const;
    QString currentLabelPath() const;
    const QImage &currentImage() const;
    const AnnotationList &currentAnnotations() const;
    bool isDirty() const;
    bool hasImages() const;
    bool hasCurrentImage() const;

    QUndoStack *undoStack() const { return m_undoStack; }

signals:
    void imageListChanged();
    void currentImageChanged();
    void dirtyChanged(bool dirty);
    void statusMessage(const QString &message);

private:
    bool loadImageAt(int index);
    void clearAll();
    void setDirty(bool dirty);

    QString m_currentDir;
    QStringList m_imagePaths;
    int m_currentIndex = -1;
    QImage m_currentImage;
    AnnotationList m_currentAnnotations;
    bool m_dirty = false;
    QUndoStack *m_undoStack = nullptr;
};

#endif // ANNOTATIONVIEWMODEL_H
