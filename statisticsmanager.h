#ifndef STATISTICSMANAGER_H
#define STATISTICSMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QVector>

struct TrainingRecord {
    int id = -1;
    QString modelName;
    QString datasetPath;
    int epochs = 0;
    int batchSize = 0;
    double learningRate = 0.0;
    int imageSize = 0;
    QString device;
    double bestMap = -1.0;
    double trainingTimeSec = 0.0;
    QString status;
    QString createdAt;
};

struct InferenceRecord {
    int id = -1;
    QString modelPath;
    QString imagePath;
    int detectionCount = 0;
    double avgConfidence = 0.0;
    double inferenceTimeMs = 0.0;
    double confThreshold = 0.0;
    double iouThreshold = 0.0;
    QString status;
    QString createdAt;
};

class StatisticsManager : public QObject
{
    Q_OBJECT

public:
    static StatisticsManager &instance();

    // 训练记录
    bool addTrainingRecord(const TrainingRecord &record);
    QVector<TrainingRecord> getAllTrainingRecords() const;
    bool clearTrainingRecords();
    bool exportTrainingRecordsToCsv(const QString &filePath) const;

    // 推理记录
    bool addInferenceRecord(const InferenceRecord &record);
    QVector<InferenceRecord> getAllInferenceRecords() const;
    bool clearInferenceRecords();
    bool exportInferenceRecordsToCsv(const QString &filePath) const;

signals:
    void recordsChanged();

private:
    explicit StatisticsManager(QObject *parent = nullptr);
    ~StatisticsManager();
    Q_DISABLE_COPY(StatisticsManager)

    void initDatabase();
    bool executeSql(const QString &sql);

    QSqlDatabase m_db;
    QString m_connectionName;
};

#endif // STATISTICSMANAGER_H
