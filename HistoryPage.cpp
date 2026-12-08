#include "HistoryPage.h"

#include "SimDatabase.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {

// 列序：目标（频段/增益/功率）→ 实测结果 → 结构参数 → 管长截断
// 截断按「一处截断 = 一个区间」展示，两段管时会有第二处截断，占两列
enum Col {
    ColBand = 0, ColGoalGain, ColGoalPout, ColVolt,
    ColPoutMin, ColPoutMax, ColPoutMean, ColGainMean,
    ColRa, ColRb, ColPitch, ColRc, ColRg, ColDel, ColFir,
    ColTube, ColCut1, ColCut2,
    ColCount
};

QTableWidgetItem* numItem(double v, int prec)
{
    auto* it = new QTableWidgetItem(QString::number(v, 'f', prec));
    it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return it;
}

QTableWidgetItem* dimItem(double v, int prec = 4)
{
    return numItem(v, prec);
}

// 0 → 破折号，避免一片 0.0000 干扰阅读
QString rangeText(double a, double b, int prec)
{
    if (a == 0.0 && b == 0.0) return QStringLiteral("—");
    return QStringLiteral("%1 – %2")
        .arg(a, 0, 'f', prec).arg(b, 0, 'f', prec);
}

} // namespace

HistoryPage::HistoryPage(SimDatabase* db, QWidget* parent)
    : QWidget(parent), m_db(db)
{
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(14);

    auto* title = new QLabel(QStringLiteral("历史记录"), this);
    title->setObjectName("pageTitle");
    l->addWidget(title);

    auto* sub = new QLabel(
        QStringLiteral("每次计算结束后，TAUAUTO 的 gain_data.txt 会被自动解析入库；"
                       "双击一条记录可打开当时的原始快照文件。表中结构参数单位均为 mm，"
                       "表格可横向滚动查看全部列。"), this);
    sub->setObjectName("pageSubtitle");
    sub->setWordWrap(true);
    l->addWidget(sub);

    // ---------- 工具条 ----------
    auto* bar = new QHBoxLayout;
    bar->setSpacing(10);

    auto* btnRefresh = new QPushButton(QStringLiteral("刷新"), this);
    btnRefresh->setObjectName("ghostBtn");
    btnRefresh->setCursor(Qt::PointingHandCursor);

    auto* btnDir = new QPushButton(QStringLiteral("打开数据目录"), this);
    btnDir->setObjectName("ghostBtn");
    btnDir->setCursor(Qt::PointingHandCursor);

    m_stat = new QLabel(this);
    m_stat->setObjectName("statLabel");
    m_stat->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    bar->addWidget(btnRefresh);
    bar->addWidget(btnDir);
    bar->addStretch(1);
    bar->addWidget(m_stat);
    l->addLayout(bar);

    // ---------- 表格 ----------
    m_table = new QTableWidget(this);
    m_table->setObjectName("historyTable");
    m_table->setColumnCount(ColCount);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("频段 (GHz)"),
        QStringLiteral("目标增益 (dB)"),
        QStringLiteral("目标功率 (W)"),
        QStringLiteral("电压 (V)"),
        QStringLiteral("最小输出 (W)"),
        QStringLiteral("最大输出 (W)"),
        QStringLiteral("平均输出 (W)"),
        QStringLiteral("平均增益 (dB)"),
        QStringLiteral("Ra (mm)"),
        QStringLiteral("Rb (mm)"),
        QStringLiteral("螺距 (mm)"),
        QStringLiteral("Rc (mm)"),
        QStringLiteral("Rg (mm)"),
        QStringLiteral("线宽 (mm)"),
        QStringLiteral("翼片角 (°)"),
        QStringLiteral("管长 (mm)"),
        QStringLiteral("截断一 (mm)"),
        QStringLiteral("截断二 (mm)"),
    });
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_table->verticalHeader()->setDefaultSectionSize(34);
    l->addWidget(m_table, 1);

    // ---------- 空状态 ----------
    m_empty = new QLabel(QStringLiteral("暂无记录。完成一次计算后这里会自动出现。"), this);
    m_empty->setObjectName("emptyHint");
    m_empty->setAlignment(Qt::AlignCenter);
    l->addWidget(m_empty, 1);
    m_empty->hide();

    auto* foot = new QLabel(
        QStringLiteral("库文件与快照均保存在程序目录下（guagua.db / snapshots/）"), this);
    foot->setObjectName("pageSubtitle");
    l->addWidget(foot);

    // ---------- 交互 ----------
    connect(btnRefresh, &QPushButton::clicked, this, [this]() { refresh(); });

    connect(btnDir, &QPushButton::clicked, this, [this]() {
        const QString dir = m_db ? m_db->dataDir() : QDir::currentPath();
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    });

    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0 || row >= m_snapshotPaths.size()) return;
        const QString snap = m_snapshotPaths.at(row);
        if (!snap.isEmpty() && QDir().exists(snap))
            QDesktopServices::openUrl(QUrl::fromLocalFile(snap));
    });

    refresh();
}

void HistoryPage::refresh()
{
    m_table->setRowCount(0);
    m_snapshotPaths.clear();

    if (!m_db || !m_db->isOpen()) {
        m_table->hide();
        m_empty->show();
        m_empty->setText(QStringLiteral("数据库未打开，无法读取历史记录。"));
        return;
    }

    const QVector<RunRow> rows = m_db->runs();
    if (rows.isEmpty()) {
        m_table->hide();
        m_empty->show();
        m_empty->setText(QStringLiteral("暂无记录。完成一次计算后这里会自动出现。"));
        m_stat->clear();
        return;
    }

    m_empty->hide();
    m_table->show();
    m_table->setRowCount(rows.size());

    for (int i = 0; i < rows.size(); ++i) {
        const RunRow& r = rows[i];
        m_snapshotPaths.append(r.snapshot);

        auto* band = new QTableWidgetItem(
            QStringLiteral("%1 – %2").arg(r.goalFmin, 0, 'f', 2).arg(r.goalFmax, 0, 'f', 2));
        band->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(i, ColBand, band);

        m_table->setItem(i, ColVolt,     numItem(r.goalV,     0));
        m_table->setItem(i, ColPoutMin,  numItem(r.poutMin,   1));   // 最小输出功率
        m_table->setItem(i, ColPoutMax,  numItem(r.poutMax,   1));
        m_table->setItem(i, ColPoutMean, numItem(r.poutMean,  1));
        m_table->setItem(i, ColGainMean, numItem(r.gainMean,  2));

        // 结构参数：直接摊开成列，不再用指纹短码
        m_table->setItem(i, ColRa,    dimItem(r.ra));
        m_table->setItem(i, ColRb,    dimItem(r.rb));
        m_table->setItem(i, ColPitch, dimItem(r.pitch));
        m_table->setItem(i, ColRc,    dimItem(r.rc));
        m_table->setItem(i, ColRg,    dimItem(r.rg));
        m_table->setItem(i, ColDel,   dimItem(r.del));
        m_table->setItem(i, ColFir,   numItem(r.fir, 0));

        m_table->setItem(i, ColTube, numItem(r.tubeLen, 2));

        // 截断：每处截断显示成一个区间；两段管时第二处落在「截断二」
        auto* cut1 = new QTableWidgetItem(rangeText(r.cut1, r.cut2, 2));
        cut1->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(i, ColCut1, cut1);

        auto* cut2 = new QTableWidgetItem(rangeText(r.cut3, r.cut4, 2));
        cut2->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_table->setItem(i, ColCut2, cut2);

        m_table->setItem(i, ColGoalGain, numItem(r.goalGain, 1));
        m_table->setItem(i, ColGoalPout, numItem(r.goalPout, 1));

        // 悬停提示：把表里放不下的信息补齐（含记录时间与快照路径）
        const QString tip =
            QStringLiteral("记录于 %1\n")
                .arg(QDateTime::fromSecsSinceEpoch(r.ts)
                         .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")))
            + QStringLiteral("结构  Ra %1  Rb %2  螺距 %3  Rc %4  Rg %5\n"
                             "线宽 %6  翼片角 %7°  管长 %8 mm")
                .arg(r.ra, 0, 'f', 4).arg(r.rb, 0, 'f', 4).arg(r.pitch, 0, 'f', 4)
                .arg(r.rc, 0, 'f', 4).arg(r.rg, 0, 'f', 4)
                .arg(r.del, 0, 'f', 4).arg(r.fir, 0, 'f', 0).arg(r.tubeLen, 0, 'f', 2)
            + QStringLiteral("\n截断一 %1   截断二 %2\n"
                             "输出 最小 %3  平均 %4  最大 %5 W\n"
                             "增益 最小 %6  平均 %7  最大 %8 dB   扫频 %9 点")
                .arg(rangeText(r.cut1, r.cut2, 2))
                .arg(rangeText(r.cut3, r.cut4, 2))
                .arg(r.poutMin, 0, 'f', 1).arg(r.poutMean, 0, 'f', 1).arg(r.poutMax, 0, 'f', 1)
                .arg(r.gainMin, 0, 'f', 2).arg(r.gainMean, 0, 'f', 2).arg(r.gainMax, 0, 'f', 2)
                .arg(r.sweepN)
            + QStringLiteral("\n目标 电压 %1 V  增益 %2 dB  功率 %3 W")
                .arg(r.goalV, 0, 'f', 0).arg(r.goalGain, 0, 'f', 1).arg(r.goalPout, 0, 'f', 1)
            + QStringLiteral("\n快照 %1").arg(r.snapshot);

        for (int c = 0; c < ColCount; ++c)
            if (auto* it = m_table->item(i, c))
                it->setToolTip(tip);
    }

    m_stat->setText(QStringLiteral("共 %1 条记录").arg(rows.size()));
}
