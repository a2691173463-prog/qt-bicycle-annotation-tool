#ifndef TRAININGDIALOG_H
#define TRAININGDIALOG_H

#include <QDialog>
#include <QJsonObject>

#include "trainingprocess.h"

class QLabel;
class QLineEdit;
class QSpinBox;
class QDoubleSpinBox;
class QTextEdit;
class QPushButton;

class TrainingDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrainingDialog(QWidget *parent = nullptr);
    ~TrainingDialog();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onSelectDataset();
    void onStartTraining();
    void onStopTraining();
    void onOutputReceived(const QString &text);
    void onErrorReceived(const QString &text);
    void onTrainingStarted();
    void onTrainingFinished(bool success, const QString &message);
    void onTrainingStatsReady(const QJsonObject &stats);

private:
    void setupUi();
    void updateButtonStates();
    void appendLog(const QString &text);

    TrainingProcess *m_trainingProcess = nullptr;

    QLabel *m_datasetPathLabel = nullptr;
    QLineEdit *m_datasetPathEdit = nullptr;
    QPushButton *m_browseButton = nullptr;

    QSpinBox *m_epochsSpinBox = nullptr;
    QSpinBox *m_batchSizeSpinBox = nullptr;
    QDoubleSpinBox *m_lrSpinBox = nullptr;
    QDoubleSpinBox *m_valRatioSpinBox = nullptr;

    QTextEdit *m_logTextEdit = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_stopButton = nullptr;

    bool m_isTraining = false;
    TrainingProcess::TrainingParams m_lastParams;
};

#endif // TRAININGDIALOG_H
