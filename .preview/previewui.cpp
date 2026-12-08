#include <QApplication>
#include <QListWidget>
#include <QTimer>
#include "guagua.h"
#include "Theme.h"

// TAUAUTO stub：离屏预览只验证界面，不需要真实仿真
SimProgress simProgress;
int runSimulation(const SimulationParams&) { return 0; }

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    applyDarkTheme(app);

    const QString out = (argc > 1) ? QString::fromLocal8Bit(argv[1])
                                   : QStringLiteral("uipreview.png");
    const int page = (argc > 2) ? atoi(argv[2]) : 5;
    const int ww = (argc > 3) ? atoi(argv[3]) : 1280;
    const int hh = (argc > 4) ? atoi(argv[4]) : 860;

    guagua w;
    w.resize(ww, hh);
    w.show();

    if (auto* nav = w.findChild<QListWidget*>(QStringLiteral("navList")))
        nav->setCurrentRow(page);

    QTimer::singleShot(1800, [&]() {
        w.grab().save(out);
        app.quit();
    });
    return app.exec();
}
