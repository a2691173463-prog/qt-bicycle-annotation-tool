#include "statisticsmanager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>
#include <QDateTime>

StatisticsManager &StatisticsManager::instance()
{
    static StatisticsManager inst;
    return inst;
}

StatisticsManager::StatisticsManager(QObject *parent)
    : QObject(parent)
{
    m_connectionName = QStringLiteral("stats_db_connection_") + QString::number(reinterpret_cast<quint64>(this));
    initDatabase();
}

StatisticsManager::~StatisticsManager()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
    // 移除命名连接
    QSqlDatabase::removeDatabase(m_connectionName);
}

void StatisticsManager::initDatabase()
{
    const QString dbPath = QDir::toNativeSeparators(
        QCoreApplication::applicationDirPath() + QStringLiteral("/../stats.db"));

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(dbPath);

    if (!m_db.open()) {
        qWarning() << "[StatsDB] 无法打开数据库:" << m_db.lastError().text();
        return;
    }

    // 创建训练记录表
    QSqlQuery createTrainTable(m_db);
    createTrainTable.exec(
        R"(
        CREATE TABLE IF NOT EXISTS training_records (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            model_name TEXT NOT NULL,
            dataset_path TEXT NOT NULL,
            epochs INTEGER NOT NULL,
            batch_size INTEGER NOT NULL,
            learning_rate REAL NOT NULL,
            image_size INTEGER NOT NULL,
            device TEXT NOT NULL,
            best_map REAL DEFAULT -1.0,
            training_time_sec REAL DEFAULT 0.0,
            status TEXT NOT NULL,
            created_at TEXT NOT NULL
        )
        )");

    // 创建推理记录表
    QSqlQuery createInferTable(m_db);
    createInferTable.exec(
        R"(
        CREATE TABLE IF NOT EXISTS inference_records (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            model_path TEXT NOT NULL,
            image_path TEXT NOT NULL,
            detection_count INTEGER DEFAULT 0,
            avg_confidence REAL DEFAULT 0.0,
            inference_time_ms REAL DEFAULT 0.0,
            conf_threshold REAL DEFAULT 0.25,
            iou_threshold REAL DEFAULT 0.45,
            status TEXT NOT NULL,
            created_at TEXT NOT NULL
        )
        )");

    qDebug() << "[StatsDB] 数据库初始化完成:" << dbPath;
}

bool StatisticsManager::addTrainingRecord(const TrainingRecord &record)
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    q.prepare(R"(
        INSERT INTO training_records
        (model_name, dataset_path, epochs, batch_size, learning_rate, image_size,
         device, best_map, training_time_sec, status, created_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
    )");
    q.bindValue(0, record.modelName);
    q.bindValue(1, record.datasetPath);
    q.bindValue(2, record.epochs);
    q.bindValue(3, record.batchSize);
    q.bindValue(4, record.learningRate);
    q.bindValue(5, record.imageSize);
    q.bindValue(6, record.device);
    q.bindValue(7, record.bestMap);
    q.bindValue(8, record.trainingTimeSec);
    q.bindValue(9, record.status);
    q.bindValue(10, record.createdAt.isEmpty() ? QDateTime::currentDateTime().toString(Qt::ISODate) : record.createdAt);

    if (!q.exec()) {
        qWarning() << "[StatsDB] 添加训练记录失败:" << q.lastError().text();
        return false;
    }
    emit recordsChanged();
    return true;
}

QVector<TrainingRecord> StatisticsManager::getAllTrainingRecords() const
{
    QVector<TrainingRecord> records;
    if (!m_db.isOpen()) return records;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral("SELECT * FROM training_records ORDER BY id ASC"))) return records;
    while (q.next()) {
        TrainingRecord r;
        r.id = q.value("id").toInt();
        r.modelName = q.value("model_name").toString();
        r.datasetPath = q.value("dataset_path").toString();
        r.epochs = q.value("epochs").toInt();
        r.batchSize = q.value("batch_size").toInt();
        r.learningRate = q.value("learning_rate").toDouble();
        r.imageSize = q.value("image_size").toInt();
        r.device = q.value("device").toString();
        r.bestMap = q.value("best_map").toDouble();
        r.trainingTimeSec = q.value("training_time_sec").toDouble();
        r.status = q.value("status").toString();
        r.createdAt = q.value("created_at").toString();
        records.append(r);
    }
    return records;
}

bool StatisticsManager::clearTrainingRecords()
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    bool ok = q.exec(QStringLiteral("DELETE FROM training_records"));
    if (ok) emit recordsChanged();
    return ok;
}

bool StatisticsManager::exportTrainingRecordsToCsv(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "ID,Model,Dataset,Epochs,Batch,LR,ImgSize,Device,mAP,Time(s),Status,Created\n";
    for (const TrainingRecord &r : getAllTrainingRecords()) {
        out << r.id << "," << r.modelName << "," << r.datasetPath << ","
            << r.epochs << "," << r.batchSize << "," << r.learningRate << ","
            << r.imageSize << "," << r.device << "," << r.bestMap << ","
            << r.trainingTimeSec << "," << r.status << "," << r.createdAt << "\n";
    }
    file.close();
    return true;
}

bool StatisticsManager::addInferenceRecord(const InferenceRecord &record)
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    q.prepare(R"(
        INSERT INTO inference_records
        (model_path, image_path, detection_count, avg_confidence, inference_time_ms,
         conf_threshold, iou_threshold, status, created_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)
    )");
    q.bindValue(0, record.modelPath);
    q.bindValue(1, record.imagePath);
    q.bindValue(2, record.detectionCount);
    q.bindValue(3, record.avgConfidence);
    q.bindValue(4, record.inferenceTimeMs);
    q.bindValue(5, record.confThreshold);
    q.bindValue(6, record.iouThreshold);
    q.bindValue(7, record.status);
    q.bindValue(8, record.createdAt.isEmpty() ? QDateTime::currentDateTime().toString(Qt::ISODate) : record.createdAt);

    if (!q.exec()) {
        qWarning() << "[StatsDB] 添加推理记录失败:" << q.lastError().text();
        return false;
    }
    emit recordsChanged();
    return true;
}

QVector<InferenceRecord> StatisticsManager::getAllInferenceRecords() const
{
    QVector<InferenceRecord> records;
    if (!m_db.isOpen()) return records;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral("SELECT * FROM inference_records ORDER BY id ASC"))) return records;
    while (q.next()) {
        InferenceRecord r;
        r.id = q.value("id").toInt();
        r.modelPath = q.value("model_path").toString();
        r.imagePath = q.value("image_path").toString();
        r.detectionCount = q.value("detection_count").toInt();
        r.avgConfidence = q.value("avg_confidence").toDouble();
        r.inferenceTimeMs = q.value("inference_time_ms").toDouble();
        r.confThreshold = q.value("conf_threshold").toDouble();
        r.iouThreshold = q.value("iou_threshold").toDouble();
        r.status = q.value("status").toString();
        r.createdAt = q.value("created_at").toString();
        records.append(r);
    }
    return records;
}

bool StatisticsManager::clearInferenceRecords()
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    bool ok = q.exec(QStringLiteral("DELETE FROM inference_records"));
    if (ok) emit recordsChanged();
    return ok;
}

bool StatisticsManager::exportInferenceRecordsToCsv(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "ID,Model,Image,Detections,AvgConf,Time(ms),ConfThre,IoUThre,Status,Created\n";
    for (const InferenceRecord &r : getAllInferenceRecords()) {
        out << r.id << "," << r.modelPath << "," << r.imagePath << ","
            << r.detectionCount << "," << r.avgConfidence << ","
            << r.inferenceTimeMs << "," << r.confThreshold << ","
            << r.iouThreshold << "," << r.status << "," << r.createdAt << "\n";
    }
    file.close();
    return true;
}
