#include "SimDatabase.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

// 列只写名字 + 约束，不写类型：SQLite 是动态类型，声明类型仅作“亲和性”提示，
// 省略后亲和性为 BLOB（绑定什么就原样存什么，不做隐式转换）。
// 唯一例外是 id 必须写 INTEGER —— 只有 "INTEGER PRIMARY KEY" 才是 rowid 的别名。
const char* const kSchema[] = {
    "CREATE TABLE IF NOT EXISTS meta("
    "  key PRIMARY KEY,"
    "  value)",

    "CREATE TABLE IF NOT EXISTS structure("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  ra, rb, pitch, rc, rg, delw, fir,"
    "  fingerprint UNIQUE)",

    "CREATE TABLE IF NOT EXISTS run("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  ts NOT NULL,"
    "  structure_id NOT NULL REFERENCES structure(id),"
    "  goal_v, goal_fmin, goal_fmax, goal_gain, goal_pout,"
    "  tube_length,"
    "  att1_a, att1_b, att1_c, att1_d,"
    "  att2_a, att2_b, att2_c, att2_d,"
    "  cut1, cut2,"
    "  cut3, cut4,"
    "  pout_min, pout_max, pout_mean,"
    "  gain_min, gain_max, gain_mean,"
    "  sweep_n,"
    "  snapshot, source_sha UNIQUE, note)",

    "CREATE TABLE IF NOT EXISTS sweep_point("
    "  run_id NOT NULL REFERENCES run(id) ON DELETE CASCADE,"
    "  idx NOT NULL,"
    "  fre, gain, pout,"
    "  PRIMARY KEY(run_id, idx))",

    "CREATE INDEX IF NOT EXISTS ix_sweep_run ON sweep_point(run_id)",
    "CREATE INDEX IF NOT EXISTS ix_run_ts    ON run(ts DESC)",
};

} // namespace

SimDatabase::~SimDatabase()
{
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    if (QSqlDatabase::contains(m_conn))
        QSqlDatabase::removeDatabase(m_conn);
}

bool SimDatabase::open(const QString& dbPath, QString* error)
{
    m_path = dbPath;
    m_dir  = QFileInfo(dbPath).absolutePath();

    if (!QDir().mkpath(m_dir)) {
        if (error) *error = QStringLiteral("无法创建目录: %1").arg(m_dir);
        return false;
    }
    QDir().mkpath(snapshotDir());

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        if (error) *error = QStringLiteral("缺少 QSQLITE 驱动（qsqlite.dll），可用驱动: %1")
                                .arg(QSqlDatabase::drivers().join(QStringLiteral(", ")));
        return false;
    }

    if (QSqlDatabase::contains(m_conn))
        m_db = QSqlDatabase::database(m_conn);
    else
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_conn);

    m_db.setDatabaseName(dbPath);
    if (!m_db.open()) {
        if (error) *error = QStringLiteral("打开数据库失败: %1").arg(m_db.lastError().text());
        return false;
    }

    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    q.exec(QStringLiteral("PRAGMA foreign_keys=ON"));

    for (const char* sql : kSchema) {
        if (!q.exec(QString::fromLatin1(sql))) {
            if (error) *error = QStringLiteral("建表失败: %1").arg(q.lastError().text());
            return false;
        }
    }

    // ---- 迁移：老库补列 ----
    // v1 → v2：run 表增加第二处截断区间 cut3 / cut4
    {
        int ver = -1;   // -1 表示新库（还没有版本号）
        if (q.exec(QStringLiteral("SELECT value FROM meta WHERE key='schema_version'")) && q.next())
            ver = q.value(0).toInt();

        if (ver < 0) {
            // 新库：上面的建表语句已是最新结构，只补版本号
            q.exec(QStringLiteral("INSERT OR REPLACE INTO meta(key, value)"
                                  " VALUES('schema_version', '2')"));
        }
        else if (ver < 2) {
            q.exec(QStringLiteral("ALTER TABLE run ADD COLUMN cut3 REAL"));
            q.exec(QStringLiteral("ALTER TABLE run ADD COLUMN cut4 REAL"));
            q.exec(QStringLiteral("INSERT OR REPLACE INTO meta(key, value)"
                                  " VALUES('schema_version', '2')"));
        }
    }

    return true;
}

QString SimDatabase::fingerprint(const GainRecord& r)
{
    // 几何参数定到 0.1 µm，避免浮点尾数把同一结构算成两个
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7")
        .arg(r.ra,    0, 'f', 4).arg(r.rb,   0, 'f', 4).arg(r.pitch, 0, 'f', 4)
        .arg(r.rc,    0, 'f', 4).arg(r.rg,   0, 'f', 4).arg(r.del,   0, 'f', 4)
        .arg(r.fir,   0, 'f', 2);
    return QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex());
}

bool SimDatabase::hasSha(const QString& sha) const
{
    if (!isOpen() || sha.isEmpty()) return false;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT 1 FROM run WHERE source_sha = ? LIMIT 1"));
    q.addBindValue(sha);
    q.exec();
    return q.next();
}

int SimDatabase::insertRun(const GainRecord& rec, const QString& sha,
                           const QString& snapshotPath, bool* existed, QString* error)
{
    if (existed) *existed = false;
    if (!isOpen()) {
        if (error) *error = QStringLiteral("数据库未打开");
        return -1;
    }
    if (!rec.valid()) {
        if (error) *error = QStringLiteral("记录无效（缺少螺距或扫频点不足）");
        return -1;
    }

    // ---- 重复检测：同一份文件内容不重复入库 ----
    if (!sha.isEmpty()) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT id FROM run WHERE source_sha = ? LIMIT 1"));
        q.addBindValue(sha);
        q.exec();
        if (q.next()) {
            if (existed) *existed = true;
            return q.value(0).toInt();
        }
    }

    // ---- 结构去重 ----
    const QString fp = fingerprint(rec);
    int structId = -1;
    {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT id FROM structure WHERE fingerprint = ? LIMIT 1"));
        q.addBindValue(fp);
        q.exec();
        if (q.next())
            structId = q.value(0).toInt();
    }

    if (!m_db.transaction()) {
        if (error) *error = QStringLiteral("开启事务失败: %1").arg(m_db.lastError().text());
        return -1;
    }

    if (structId < 0) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "INSERT INTO structure(ra, rb, pitch, rc, rg, delw, fir, fingerprint)"
            " VALUES(?,?,?,?,?,?,?,?)"));
        q.addBindValue(rec.ra);   q.addBindValue(rec.rb);   q.addBindValue(rec.pitch);
        q.addBindValue(rec.rc);   q.addBindValue(rec.rg);   q.addBindValue(rec.del);
        q.addBindValue(rec.fir);  q.addBindValue(fp);
        if (!q.exec()) {
            if (error) *error = QStringLiteral("写入结构失败: %1").arg(q.lastError().text());
            m_db.rollback();
            return -1;
        }
        structId = q.lastInsertId().toInt();
    }

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO run(ts, structure_id,"
        " goal_v, goal_fmin, goal_fmax, goal_gain, goal_pout,"
        " tube_length,"
        " att1_a, att1_b, att1_c, att1_d,"
        " att2_a, att2_b, att2_c, att2_d,"
        " cut1, cut2, cut3, cut4,"
        " pout_min, pout_max, pout_mean,"
        " gain_min, gain_max, gain_mean,"
        " sweep_n, snapshot, source_sha, note)"
        " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    int i = 0;
    q.addBindValue(QDateTime::currentSecsSinceEpoch());                   ++i;  // ts
    q.addBindValue(structId);                                            ++i;
    q.addBindValue(rec.goalV);    q.addBindValue(rec.goalFmin);          i += 2;
    q.addBindValue(rec.goalFmax); q.addBindValue(rec.goalGain);          i += 2;
    q.addBindValue(rec.goalPout);                                        ++i;
    q.addBindValue(rec.tubeLen);                                         ++i;
    q.addBindValue(rec.a1); q.addBindValue(rec.b1);                      i += 2;
    q.addBindValue(rec.c1); q.addBindValue(rec.d1);                      i += 2;
    q.addBindValue(rec.a2); q.addBindValue(rec.b2);                      i += 2;
    q.addBindValue(rec.c2); q.addBindValue(rec.d2);                      i += 2;
    q.addBindValue(rec.cut1); q.addBindValue(rec.cut2);                  i += 2;
    q.addBindValue(rec.cut3); q.addBindValue(rec.cut4);                  i += 2;
    q.addBindValue(rec.poutMin); q.addBindValue(rec.poutMax);            i += 2;
    q.addBindValue(rec.poutMean);                                        ++i;
    q.addBindValue(rec.gainMin); q.addBindValue(rec.gainMax);            i += 2;
    q.addBindValue(rec.gainMean);                                        ++i;
    q.addBindValue(rec.sweep.size());                                    ++i;
    q.addBindValue(snapshotPath);  ++i;
    q.addBindValue(sha);           ++i;
    q.addBindValue(QString());     ++i;   // note 一期留空
    Q_UNUSED(i);

    if (!q.exec()) {
        if (error) *error = QStringLiteral("写入运行记录失败: %1").arg(q.lastError().text());
        m_db.rollback();
        return -1;
    }
    const int runId = q.lastInsertId().toInt();

    // ---- 逐频点 ----
    QSqlQuery sp(m_db);
    sp.prepare(QStringLiteral("INSERT INTO sweep_point(run_id, idx, fre, gain, pout)"
                              " VALUES(?,?,?,?,?)"));
    for (int k = 0; k < rec.sweep.size(); ++k) {
        const SweepRow& s = rec.sweep[k];
        sp.addBindValue(runId);
        sp.addBindValue(k);
        sp.addBindValue(s.fre);
        sp.addBindValue(s.gain);
        sp.addBindValue(s.pout);
        if (!sp.exec()) {
            if (error) *error = QStringLiteral("写入扫频点失败: %1").arg(sp.lastError().text());
            m_db.rollback();
            return -1;
        }
    }

    if (!m_db.commit()) {
        if (error) *error = QStringLiteral("提交失败: %1").arg(m_db.lastError().text());
        m_db.rollback();
        return -1;
    }
    return runId;
}

int SimDatabase::repairTruncationFromSnapshots()
{
    if (!isOpen()) return 0;

    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral(
            "SELECT id, snapshot FROM run"
            " WHERE (cut1 IS NULL OR cut1 = 0) AND (cut2 IS NULL OR cut2 = 0)"
            "   AND snapshot IS NOT NULL AND snapshot <> ''")))
        return 0;

    QVector<QPair<int, QString>> todo;
    while (q.next())
        todo.append({ q.value(0).toInt(), q.value(1).toString() });

    int fixed = 0;
    for (const auto& item : todo) {
        if (!QFileInfo::exists(item.second)) continue;
        const GainParseResult p = readGainData(item.second);
        if (!p.ok) continue;
        // 原文确实没有截断（均匀管）就不动它，避免每次启动重复写
        if (p.record.cut1 == 0 && p.record.cut2 == 0
            && p.record.cut3 == 0 && p.record.cut4 == 0) continue;

        QSqlQuery u(m_db);
        u.prepare(QStringLiteral("UPDATE run SET cut1=?, cut2=?, cut3=?, cut4=? WHERE id=?"));
        u.addBindValue(p.record.cut1);
        u.addBindValue(p.record.cut2);
        u.addBindValue(p.record.cut3);
        u.addBindValue(p.record.cut4);
        u.addBindValue(item.first);
        if (u.exec()) ++fixed;
    }
    return fixed;
}

QVector<RunRow> SimDatabase::runs(int limit) const
{
    QVector<RunRow> out;
    if (!isOpen()) return out;

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT r.id, r.ts, r.goal_v, r.goal_fmin, r.goal_fmax, r.goal_gain, r.goal_pout,"
        "       r.tube_length, r.cut1, r.cut2, r.cut3, r.cut4,"
        "       r.pout_min, r.pout_max, r.pout_mean,"
        "       r.gain_min, r.gain_max, r.gain_mean,"
        "       r.sweep_n, r.snapshot, r.source_sha, r.note,"
        "       s.ra, s.rb, s.pitch, s.rc, s.rg, s.delw, s.fir"
        "  FROM run r JOIN structure s ON s.id = r.structure_id"
        " ORDER BY r.ts DESC, r.id DESC LIMIT ?"));
    q.addBindValue(limit);
    if (!q.exec()) return out;

    while (q.next()) {
        RunRow r;
        int c = 0;
        r.id        = q.value(c++).toInt();
        r.ts        = q.value(c++).toLongLong();
        r.goalV     = q.value(c++).toDouble();
        r.goalFmin  = q.value(c++).toDouble();
        r.goalFmax  = q.value(c++).toDouble();
        r.goalGain  = q.value(c++).toDouble();
        r.goalPout  = q.value(c++).toDouble();
        r.tubeLen   = q.value(c++).toDouble();
        r.cut1      = q.value(c++).toDouble();
        r.cut2      = q.value(c++).toDouble();
        r.cut3      = q.value(c++).toDouble();
        r.cut4      = q.value(c++).toDouble();
        r.poutMin   = q.value(c++).toDouble();
        r.poutMax   = q.value(c++).toDouble();
        r.poutMean  = q.value(c++).toDouble();
        r.gainMin   = q.value(c++).toDouble();
        r.gainMax   = q.value(c++).toDouble();
        r.gainMean  = q.value(c++).toDouble();
        r.sweepN    = q.value(c++).toInt();
        r.snapshot  = q.value(c++).toString();
        r.sha       = q.value(c++).toString();
        r.note      = q.value(c++).toString();
        r.ra        = q.value(c++).toDouble();
        r.rb        = q.value(c++).toDouble();
        r.pitch     = q.value(c++).toDouble();
        r.rc        = q.value(c++).toDouble();
        r.rg        = q.value(c++).toDouble();
        r.del       = q.value(c++).toDouble();
        r.fir       = q.value(c++).toDouble();
        out.append(r);
    }
    return out;
}

QVector<SweepRow> SimDatabase::sweepPoints(int runId) const
{
    QVector<SweepRow> out;
    if (!isOpen()) return out;

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT fre, gain, pout FROM sweep_point WHERE run_id = ? ORDER BY idx"));
    q.addBindValue(runId);
    if (!q.exec()) return out;

    while (q.next())
        out.append({ q.value(0).toDouble(), q.value(1).toDouble(), q.value(2).toDouble() });
    return out;
}
