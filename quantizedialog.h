#ifndef QUANTIZATIONDIALOG_H
#define QUANTIZATIODIALOG_H

#include <QDialog>
#include <QProcess>
#include <QWidget>

class QLabel;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QTextEdit;
class QPushButton;
class QCheckBox;

class QuantizeProcess;

class QuantizeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit QuantizeDialog(QWidget *parent = nullptr);
    ~QuantizeDialog();

signals:
    void quantizeFinished(const QString &modelPath);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onSelectModel();
    void onSelectDataset();
    void onStartQuantize();
    void onStopQuantize();
    void onOutputReceived(const QString &text);
    void onErrorReceived(const QString &text);
    void onQuantizeStarted();
    void onQuantizeFinished(bool success, const QString &message);

private:
    void setupUi();
    void updateButtonStates();
    void appendLog(const QString &text);
    QString findDefaultModel();

    QuantizeProcess *m_quantizeProcess = nullptr;

    QLabel *m_modelPathLabel = nullptr;
    QLineEdit *m_modelPathEdit = nullptr;
    QPushButton *m_browseModelButton = nullptr;

    QLabel *m_datasetPathLabel = nullptr;
    QLineEdit *m_datasetPathEdit = nullptr;
    QPushButton *m_browseDatasetButton = nullptr;

    QComboBox *m_formatComboBox = nullptr;
    QComboBox *m_quantModeComboBox = nullptr;
    QSpinBox *m_batchSizeSpinBox = nullptr;
    QSpinBox *mImgSizeSpinBox = nullptr;
    QSpinBox *m_epochsSpinBox = nullptr;
    QComboBox *m_deviceComboBox = nullptr;

    QTextEdit *m_logTextEdit = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_stopButton = nullptr;

    bool m_isQuantizing = false;
    QString m_lastExportedPath;
};

#endif // QUANTIZATIODIALOG_H
