#pragma once

// 仿真结果库（SQLite）
// ---------------------------------------------------------------------------
// 三张表：structure（几何去重）/ run（一次交付）/ sweep_point（逐频点）
// 一期只做写入与列表读取，不改任何 TAUAUTO 逻辑。
// ---------------------------------------------------------------------------

#include <QDateTime>
#include <QSqlDatabase>
#include <QString>
#include <QVector>

#include "GainDataReader.h"

struct RunRow
{
    int     id = 0;
    qint64  ts = 0;
    double  goalV = 0, goalFmin = 0, goalFmax = 0, goalGain = 0, goalPout = 0;
    double  tubeLen = 0;
    double  cut1 = 0, cut2 = 0;     // 第一处截断区间：起 / 终
    double  cut3 = 0, cut4 = 0;     // 第二处截断区间：起 / 终
    double  poutMin = 0, poutMax = 0, poutMean = 0;
    double  gainMin = 0, gainMax = 0, gainMean = 0;
    int     sweepN = 0;
    double  ra = 0, rb = 0, pitch = 0, rc = 0, rg = 0, del = 0, fir = 0;
    QString sha;            // 原始文件 sha256
    QString snapshot;       // 快照绝对路径
    QString note;
};

class SimDatabase
{
public:
    SimDatabase() = default;
    ~SimDatabase();

    bool open(const QString& dbPath, QString* error = nullptr);
    bool isOpen() const { return m_db.isOpen(); }
    QString path() const { return m_path; }
    QString dataDir() const { return m_dir; }
    QString snapshotDir() const { return m_dir + QStringLiteral("/snapshots"); }

    bool hasSha(const QString& sha) const;

    // 写入一次交付；existed 返回是否因重复而未写入
    int insertRun(const GainRecord& rec, const QString& sha,
                  const QString& snapshotPath, bool* existed = nullptr,
                  QString* error = nullptr);

    QVector<RunRow> runs(int limit = 500) const;
    QVector<SweepRow> sweepPoints(int runId) const;

    // 用快照原文重解析，补齐老记录里缺失的截断区间（旧解析器的 bug）
    // 返回实际修复的条数；没有需要修的记录时返回 0，可安全地在启动时调用
    int repairTruncationFromSnapshots();

    // 结构指纹（几何参数四舍五入后算 sha1）
    static QString fingerprint(const GainRecord& rec);

private:
    QSqlDatabase m_db;
    QString      m_path;
    QString      m_dir;
    QString      m_conn = QStringLiteral("simdb");
};
