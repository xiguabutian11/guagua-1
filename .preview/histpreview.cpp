// 历史记录页离屏渲染（仅用于开发期目检，不参与正式工程）
#include <QApplication>
#include <QPixmap>

#include "Theme.h"
#include "SimDatabase.h"
#include "HistoryPage.h"

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    applyDarkTheme(app);

    if (argc < 3) return 1;

    SimDatabase db;
    QString err;
    if (!db.open(QString::fromUtf8(argv[1]), &err))
        qWarning("open failed: %s", qPrintable(err));

    auto* page = new HistoryPage(&db);
    page->setAttribute(Qt::WA_StyledBackground, true);
    page->setStyleSheet(QStringLiteral("HistoryPage { background-color: #14181F; }"));
    page->setFixedSize(1700, 470);
    page->show();

    QApplication::processEvents();
    page->grab().save(QString::fromUtf8(argv[2]));
    return 0;
}
