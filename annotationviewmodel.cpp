#include "annotationviewmodel.h"

#include <QDir>
#include <QFileInfo>
#include <QUndoCommand>

#include "yoloannotationio.h"

// Undo command that stores full annotation list before/after change
class AnnotationsUndoCommand : public QUndoCommand
{
public:
    AnnotationsUndoCommand(const AnnotationList &oldState,
                          const AnnotationList &newState,
                          AnnotationViewModel *vm,
                          const QString &description,
                          QUndoCommand *parent = nullptr)
        : QUndoCommand(description, parent)
        , m_oldState(oldState)
        , m_newState(newState)
        , m_viewModel(vm)
    {}

    void undo() override {
        m_viewModel->setCurrentAnnotationsDirect(m_oldState);
    }

    void redo() override {
        m_viewModel->setCurrentAnnotationsDirect(m_newState);
    }

private:
    AnnotationList m_oldState;
    AnnotationList m_newState;
    AnnotationViewModel *m_viewModel = nullptr;
};

AnnotationViewModel::AnnotationViewModel(QObject *parent)
    : QObject(parent)
    , m_undoStack(new QUndoStack(this))
{
}

bool AnnotationViewModel::openDirectory(const QString &dirPath)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        emit statusMessage(QStringLiteral("目录不存在：%1").arg(dirPath));
        return false;
    }

    const QStringList filters = {
        QStringLiteral("*.jpg"),
        QStringLiteral("*.jpeg"),
        QStringLiteral("*.png"),
        QStringLiteral("*.bmp"),
        QStringLiteral("*.webp")
    };

    const QFileInfoList files = dir.entryInfoList(filters, QDir::Files, QDir::Name | QDir::IgnoreCase);

    clearAll();
    m_currentDir = dir.absolutePath();
    for (const QFileInfo &fileInfo : files) {
        m_imagePaths.append(fileInfo.absoluteFilePath());
    }

    emit imageListChanged();

    if (m_imagePaths.isEmpty()) {
        emit statusMessage(QStringLiteral("该文件夹中没有可标注的图片文件。"));
        emit currentImageChanged();
        return false;
    }

    return loadImageAt(0);
}

bool AnnotationViewModel::setCurrentIndex(int index)
{
    if (index < 0 || index >= m_imagePaths.size()) {
        return false;
    }

    if (index == m_currentIndex && !m_currentImage.isNull()) {
        return true;
    }

    return loadImageAt(index);
}

bool AnnotationViewModel::nextImage()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imagePaths.size() - 1) {
        return false;
    }
    return loadImageAt(m_currentIndex + 1);
}

bool AnnotationViewModel::previousImage()
{
    if (m_currentIndex <= 0) {
        return false;
    }
    return loadImageAt(m_currentIndex - 1);
}

bool AnnotationViewModel::saveCurrent(QString *errorMessage)
{
    if (m_currentImage.isNull() || currentImagePath().isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("当前没有可保存的图片。\n请先打开图片目录。");
        }
        return false;
    }

    if (!YoloAnnotationIo::writeAnnotations(currentLabelPath(), m_currentImage.size(), m_currentAnnotations, errorMessage)) {
        return false;
    }

    setDirty(false);
    emit statusMessage(QStringLiteral("已保存：%1").arg(QFileInfo(currentLabelPath()).fileName()));
    return true;
}

void AnnotationViewModel::setCurrentAnnotations(const AnnotationList &annotations)
{
    // Push undo command if state actually changed
    if (annotations != m_currentAnnotations) {
        m_undoStack->push(new AnnotationsUndoCommand(m_currentAnnotations, annotations, this,
            QStringLiteral("标注变更")));
    }
    setDirty(true);
    emit currentImageChanged();
}

// Private helper used by undo command (no undo stack push)
void AnnotationViewModel::setCurrentAnnotationsDirect(const AnnotationList &annotations)
{
    m_currentAnnotations = annotations;
    m_dirty = true;
    emit dirtyChanged(true);
    emit currentImageChanged();
}

QString AnnotationViewModel::currentDirectory() const
{
    return m_currentDir;
}

QStringList AnnotationViewModel::imagePaths() const
{
    return m_imagePaths;
}

QStringList AnnotationViewModel::imageFileNames() const
{
    QStringList names;
    names.reserve(m_imagePaths.size());
    for (const QString &path : m_imagePaths) {
        names.append(QFileInfo(path).fileName());
    }
    return names;
}

int AnnotationViewModel::currentIndex() const
{
    return m_currentIndex;
}

int AnnotationViewModel::imageCount() const
{
    return m_imagePaths.size();
}

QString AnnotationViewModel::currentImagePath() const
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imagePaths.size()) {
        return {};
    }
    return m_imagePaths.at(m_currentIndex);
}

QString AnnotationViewModel::currentImageName() const
{
    return QFileInfo(currentImagePath()).fileName();
}

QString AnnotationViewModel::currentLabelPath() const
{
    const QFileInfo imageInfo(currentImagePath());
    if (!imageInfo.exists()) {
        return {};
    }
    return imageInfo.absolutePath() + QDir::separator() + imageInfo.completeBaseName() + QStringLiteral(".txt");
}

const QImage &AnnotationViewModel::currentImage() const
{
    return m_currentImage;
}

const AnnotationList &AnnotationViewModel::currentAnnotations() const
{
    return m_currentAnnotations;
}

bool AnnotationViewModel::isDirty() const
{
    return m_dirty;
}

bool AnnotationViewModel::hasImages() const
{
    return !m_imagePaths.isEmpty();
}

bool AnnotationViewModel::hasCurrentImage() const
{
    return !m_currentImage.isNull();
}

bool AnnotationViewModel::loadImageAt(int index)
{
    if (index < 0 || index >= m_imagePaths.size()) {
        return false;
    }

    const QString imagePath = m_imagePaths.at(index);
    QImage image(imagePath);
    if (image.isNull()) {
        emit statusMessage(QStringLiteral("图片加载失败：%1").arg(QFileInfo(imagePath).fileName()));
        return false;
    }

    QString ioError;
    QStringList warnings;
    const QFileInfo imageInfo(imagePath);
    const QString labelPath = imageInfo.absolutePath() + QDir::separator() + imageInfo.completeBaseName() + QStringLiteral(".txt");
    const AnnotationList annotations = YoloAnnotationIo::readAnnotations(labelPath,
                                                                         image.size(),
                                                                         &warnings,
                                                                         &ioError);


    m_currentIndex = index;
    m_currentImage = image;
    m_currentAnnotations = annotations;
    setDirty(false);

    emit currentImageChanged();

    if (!ioError.isEmpty()) {
        emit statusMessage(ioError);
    } else if (!warnings.isEmpty()) {
        emit statusMessage(warnings.join(QStringLiteral("；")));
    } else {
        emit statusMessage(QStringLiteral("已加载：%1").arg(QFileInfo(imagePath).fileName()));
    }

    return true;
}

void AnnotationViewModel::clearAll()
{
    m_currentDir.clear();
    m_imagePaths.clear();
    m_currentIndex = -1;
    m_currentImage = QImage();
    m_currentAnnotations.clear();
    setDirty(false);
}

void AnnotationViewModel::setDirty(bool dirty)
{
    if (m_dirty == dirty) {
        return;
    }

    m_dirty = dirty;
    emit dirtyChanged(m_dirty);
}
