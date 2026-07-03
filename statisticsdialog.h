#ifndef STATISTICSDIALOG_H
#define STATISTICSDIALOG_H

#include <QDialog>
#include <QVector>
#include <QWidget>

struct TrainingRecord;
struct InferenceRecord;

class QTableWidget;
class QChartView;

class StatisticsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit StatisticsDialog(QWidget *parent = nullptr);
    ~StatisticsDialog();

private slots:
    void onRefresh();
    void onClearTraining();
    void onClearInference();
    void onExportTraining();
    void onExportInference();
    void onTrainingTableSelectionChanged();

private:
    void setupUi();
    void loadData();
    void rebuildTrainingChart();
    void rebuildInferenceChart();
    void rebuildEpochChart(const QString &modelName);

    QWidget *m_trainingTab = nullptr;
    QWidget *m_inferenceTab = nullptr;
    QTableWidget *m_trainingTable = nullptr;
    QTableWidget *m_inferenceTable = nullptr;
    QChartView *m_trainingChartView = nullptr;
    QChartView *m_inferenceChartView = nullptr;
};

#endif // STATISTICSDIALOG_H
