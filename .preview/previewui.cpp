#include <QApplication>
#include <QComboBox>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>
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
    const QString mode = (argc > 5) ? QString::fromLocal8Bit(argv[5]) : QString();
    const bool demo = (mode == QStringLiteral("demo"));

    guagua w;
    w.resize(ww, hh);
    w.show();

    if (auto* nav = w.findChild<QListWidget*>(QStringLiteral("navList")))
        nav->setCurrentRow(page);

    // demo：点击「新增跳变方案」3 次并填入示例跳变点（仅截图用）
    if (demo) {
        QTimer::singleShot(100, [&]() {
            for (auto* b : w.findChildren<QPushButton*>())
                if (b->text().contains(QStringLiteral("新增跳变方案"))) {
                    b->click(); b->click(); b->click();
                    break;
                }
            const QStringList preset = { "10", "2,8,15,19", "2,4,8,11,15,17,19" };
            int k = 0;
            for (auto* e : w.findChildren<QLineEdit*>())
                if (e->placeholderText().contains(QStringLiteral("2,8,15,19"))
                    && k < preset.size())
                    e->setText(preset[k++]);
        });
    }

    // combo=N：切换「输出功率扫频」页的跳变序列选择框（N 为下拉项下标，仅验证用）
    if (mode.startsWith(QStringLiteral("combo="))) {
        const int idx = mode.mid(6).toInt();
        QTimer::singleShot(400, [&]() {
            if (auto* cb = w.findChild<QComboBox*>(QStringLiteral("sweepCombo")))
                cb->setCurrentIndex(idx);
        });
    }

    QTimer::singleShot(1800, [&]() {
        w.grab().save(out);
        app.quit();
    });
    return app.exec();
}
