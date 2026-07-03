#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>
#include <QList>

#include "annotationcanvas.h"

class QAction;
class QComboBox;
class AnnotationViewModel;
class QLabel;
class QListWidget;
class QCloseEvent;
class TrainingDialog;
class QuantizeDialog;
class InferenceDialog;
class StatisticsDialog;
class CategoryDialog;
class DatasetDialog;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void openFolder();
    void saveCurrent();
    void onPreviousImage();
    void onNextImage();
    void onImageSelectionChanged(int row);
    void onAnnotationSelectionChanged(int row);
    void onCanvasAnnotationsChanged();
    void onCanvasSelectionChanged(int index);
    void onDeleteSelectedAnnotation();
    void refreshImageList();
    void syncCurrentImage();
    void updateStatusIndicators();
    void updateActionStates();
    void openTrainingDialog();
    void openQuantizeDialog();
    void openInferenceDialog();
    void openStatisticsDialog();
    void openCategoryDialog();
    void openDatasetDialog();
    void onActiveCategoryChanged(int index);
    void onDetectionsReady(const QList<struct DetectionBox> &detections,
                           const QString &imagePath,
                           const QString &modelPath);

private:
    void setupUi();
    void setupActions();
    void setupConnections();
    void applyWindowStyle();
    void refreshAnnotationList();
    void refreshCategoryComboBox();
    bool confirmNavigateAway(const QString &targetAction);

    AnnotationViewModel *m_viewModel = nullptr;
    AnnotationCanvas *m_canvas = nullptr;
    QListWidget *m_imageListWidget = nullptr;
    QListWidget *m_annotationListWidget = nullptr;
    QLabel *m_imageInfoLabel = nullptr;
    QLabel *m_countInfoLabel = nullptr;
    QLabel *m_dirtyInfoLabel = nullptr;

    QAction *m_openFolderAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_previousAction = nullptr;
    QAction *m_nextAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_trainAction = nullptr;
    QAction *m_quantizeAction = nullptr;
    QAction *m_inferenceAction = nullptr;
    QAction *m_statisticsAction = nullptr;
    QAction *m_categoryAction = nullptr;
    QAction *m_datasetAction = nullptr;
    QComboBox *m_categoryComboBox = nullptr;
};

#endif // MAINWINDOW_H
