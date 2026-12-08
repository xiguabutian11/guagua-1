#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QDir>

#include "GainDataReader.h"
#include "SimDatabase.h"

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    const QString gain = argc > 1
        ? QString::fromLocal8Bit(argv[1])
        : QStringLiteral("C:/Users/liu/Desktop/guagua/TAUAUTO/SESAN1/SESAN/gain_data.txt");

    const GainParseResult pr = readGainData(gain);
    qDebug() << "parse ok =" << pr.ok << pr.error << "warnings =" << pr.record.warnings;
    if (!pr.ok) return 1;

    const GainRecord& r = pr.record;
    qDebug() << "design: V" << r.goalV << "band" << r.goalFmin << r.goalFmax
             << "gain" << r.goalGain << "pout" << r.goalPout;
    qDebug() << "struct: ra" << r.ra << "rb" << r.rb << "pitch" << r.pitch
             << "rc" << r.rc << "rg" << r.rg << "del" << r.del << "fir" << r.fir;
    qDebug() << "tube:" << r.tubeLen << "att1" << r.a1 << r.b1 << r.c1 << r.d1
             << "att2" << r.a2 << r.b2 << r.c2 << r.d2 << "cut" << r.cut1 << r.cut2;
    qDebug() << "sweep n =" << r.sweep.size() << "pout" << r.poutMin << r.poutMax << r.poutMean
             << "gain" << r.gainMin << r.gainMax << r.gainMean;

    QFile::remove(QStringLiteral("dbg.db"));
    QFile::remove(QStringLiteral("dbg.db-wal"));
    QFile::remove(QStringLiteral("dbg.db-shm"));

    SimDatabase db;
    QString err;
    if (!db.open(QStringLiteral("dbg.db"), &err)) {
        qDebug() << "DB open failed:" << err;
        return 2;
    }
    qDebug() << "db drivers:" << QSqlDatabase::drivers();

    const QString sha = fileSha256(gain);
    bool existed = false;
    int id = db.insertRun(r, sha, QStringLiteral("snap_x.txt"), &existed, &err);
    qDebug() << "insert ->" << id << "existed" << existed << "err" << err;

    int id2 = db.insertRun(r, sha, QStringLiteral("snap_x.txt"), &existed, &err);
    qDebug() << "insert again ->" << id2 << "existed" << existed;

    const auto rows = db.runs();
    qDebug() << "rows =" << rows.size();
    for (const RunRow& x : rows)
        qDebug() << "  id" << x.id << "band" << x.goalFmin << x.goalFmax
                 << "V" << x.goalV << "len" << x.tubeLen
                 << "pmin" << x.poutMin << "n" << x.sweepN << "code" << x.structCode
                 << "sha" << x.sha.left(8);

    const auto pts = db.sweepPoints(id);
    qDebug() << "points =" << pts.size()
             << (pts.isEmpty() ? 0.0 : pts.first().fre)
             << (pts.isEmpty() ? 0.0 : pts.last().fre);
    return 0;
}
