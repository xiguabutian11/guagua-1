// 截断回填逻辑验证（开发期用，不参与正式工程）
#include <QCoreApplication>
#include <QDebug>

#include "SimDatabase.h"

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (argc < 2) return 1;

    SimDatabase db;
    QString err;
    if (!db.open(QString::fromUtf8(argv[1]), &err)) {
        qWarning() << "open failed:" << err;
        return 2;
    }

    const int n = db.repairTruncationFromSnapshots();
    qInfo() << "repaired =" << n;

    for (const RunRow& r : db.runs()) {
        qInfo().nospace()
            << "run " << r.id << "  tube " << r.tubeLen
            << "  cut1 " << r.cut1 << " cut2 " << r.cut2
            << " cut3 " << r.cut3 << " cut4 " << r.cut4
            << "  poutMin " << r.poutMin << "  ra " << r.ra;
    }
    return 0;
}
