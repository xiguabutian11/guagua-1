#include "guagua.h"
#include "HistoryPage.h"
#include "GainDataReader.h"
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QScrollArea>
#include <QFile>
#include <QSignalBlocker>
#include <QFileInfo>
#include <QDir>
#include <QCoreApplication>
#include <QTextStream>
#include <QRegularExpression>
#include <QDebug>
#include <algorithm>
#include <Windows.h>

// Defined in TAUAUTO project (TAUAUTO/main.cpp, TAUAUTO/data_globals.cpp)
extern int runSimulation(const SimulationParams& params);
extern SimProgress simProgress;

// ====================== 色散曲线数据（output.txt） ======================
// 与 TAUAUTO 的 detectProjectRoot() 同一判据：从 exe 目录向上找「含 TAUAUTO + project_5」的目录，
// 因此换盘符 / 换机器都无需改代码。
// 文件格式：一行表头 + 每行 "f vp phi kc alpha"
static QString projectRoot()
{
    QDir d(QCoreApplication::applicationDirPath());
    for (int up = 0; up < 5; ++up) {
        if (QDir(d.filePath(QStringLiteral("TAUAUTO"))).exists()
            && QDir(d.filePath(QStringLiteral("project_5"))).exists())
            return d.absolutePath();
        if (!d.cdUp()) break;
    }
    return QDir::currentPath();
}

static const QString& outputTxtPath()
{
    static const QString p =
        projectRoot() + QStringLiteral("/TAUAUTO/SESAN1/SESAN/output.txt");
    return p;
}

// 解析失败/写一半的行直接跳过；文件不完整时保留旧曲线
static void loadDispersion(QVector<QPointF>& vpPts, QVector<QPointF>& kcPts)
{
    QFile f(outputTxtPath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QVector<QPointF> vps, kcs;
    QTextStream in(&f);
    const QString first = in.readLine();    // 表头
    Q_UNUSED(first);
    while (!in.atEnd()) {
        const QStringList tok = in.readLine().trimmed().split(QRegularExpression("\\s+"),
                                                              Qt::SkipEmptyParts);
        if (tok.size() < 5) continue;
        bool okF = false, okVp = false, okKc = false;
        const double fv  = tok[0].toDouble(&okF);
        const double vp  = tok[1].toDouble(&okVp);
        const double kc  = tok[3].toDouble(&okKc);
        if (!okF || !okVp || !okKc) continue;
        vps.append(QPointF(fv, vp));
        kcs.append(QPointF(fv, kc));
    }
    if (vps.size() < 2) return;             // 半截文件：丢弃，保留旧数据

    std::sort(vps.begin(), vps.end(), [](const QPointF& a, const QPointF& b) { return a.x() < b.x(); });
    std::sort(kcs.begin(), kcs.end(), [](const QPointF& a, const QPointF& b) { return a.x() < b.x(); });
    vpPts = vps;
    kcPts = kcs;
}

// ====================== 结果库：gain_data.txt 位置 ======================
// writeDataToFile("gain_data.txt", ...) 写的是相对路径，落点跟着进程工作目录走。
// 因此在几个候选位置里挑“最后被修改过”的那份，避免因为工作目录不同而漏记。
static QString resolveGainDataPath()
{
    QStringList cands;
    cands << QDir::currentPath() + QStringLiteral("/gain_data.txt");
    cands << QCoreApplication::applicationDirPath() + QStringLiteral("/gain_data.txt");
    cands << QFileInfo(outputTxtPath()).absolutePath() + QStringLiteral("/gain_data.txt");

    QString best;
    QDateTime bestTs;
    for (const QString& c : cands) {
        QFileInfo fi(c);
        if (!fi.exists()) continue;
        if (best.isEmpty() || fi.lastModified() > bestTs) {
            best   = c;
            bestTs = fi.lastModified();
        }
    }
    return best;
}

namespace {
// 只比较界面上真正用到的字段，避免每 200ms 无谓重绘
bool sameProgress(const SimProgress& a, const SimProgress& b)
{
    return a.Ra == b.Ra && a.Rb == b.Rb && a.L == b.L && a.Rc == b.Rc && a.Rg == b.Rg
        && a.width == b.width && a.angle == b.angle
        && a.bestV == b.bestV && a.tubeLength == b.tubeLength && a.tubeType == b.tubeType
        && a.stage == b.stage
        && a.L_cut1 == b.L_cut1 && a.L_cut2 == b.L_cut2
        && a.att1_A == b.att1_A && a.att1_B == b.att1_B
        && a.att1_C == b.att1_C && a.att1_D == b.att1_D
        && a.att2_A == b.att2_A && a.att2_B == b.att2_B
        && a.att2_C == b.att2_C && a.att2_D == b.att2_D;
}

// 解析「2,8,15,19」形式的跳变点输入（逗号/空格/分号分隔均可）
// 规则：至少 1 个整数，范围 0–19（对应 N_tiaobian 的速度曲线取点序号），不可重复
bool parseJumpPoints(const QString& text, std::vector<int>& out, QString* err)
{
    out.clear();
    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[,\\s，、;；]+")),
                                         Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        if (err) *err = QStringLiteral("请填写跳变点位置，例如 2,8,15,19");
        return false;
    }
    for (const QString& s : parts) {
        bool ok = false;
        const int v = s.toInt(&ok);
        if (!ok) {
            if (err) *err = QStringLiteral("「%1」不是整数").arg(s);
            return false;
        }
        if (v < 0 || v > 19) {
            if (err) *err = QStringLiteral("跳变点 %1 超出范围（有效 0–19）").arg(v);
            return false;
        }
        if (std::find(out.begin(), out.end(), v) != out.end()) {
            if (err) *err = QStringLiteral("跳变点 %1 重复").arg(v);
            return false;
        }
        out.push_back(v);
    }
    return true;
}
} // namespace

// ====================== SimulationThread ======================
void SimulationThread::run() {
    // Allocate a console window so simulation's std::cout/cerr output is visible
    if (AllocConsole()) {
        FILE* f;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
        freopen_s(&f, "CONIN$",  "r", stdin);
    }

    int result = runSimulation(m_params);
    emit finished(result);
}

// ====================== guagua main window ======================
guagua::guagua(QWidget* parent)
    : QMainWindow(parent)
{
    ui.setupUi(this);

    // 参数设置页默认值（可改参数）
    ui.lineEdit->setText("8");      // 扫描采样点数
    ui.lineEdit_2->setText("200");  // 电压单边误差值
    ui.lineEdit_8->setText("500");  // 电压优化初始步长
    ui.lineEdit_9->setText("1");    // 色散数据初始频率
    ui.lineEdit_10->setText("0.5"); // 色散数据间隔频率值
    ui.lineEdit_11->setText("4");   // 扫频点个数
    setWindowTitle("行波管自动化仿真 · TAUAUTO");
    setMinimumSize(1120, 760);

    QWidget* cw = ui.centralWidget;

    // =============================================================
    // 1. 从 Designer 堆栈中拆出页面，重新组织导航结构
    //    （所有控件对象名保持不变，TAUAUTO 逻辑零改动）
    // =============================================================

    // --- 欢迎页(page_3)不再使用 ---
    QWidget* oldWelcome = ui.stackedWidget->widget(0);
    ui.stackedWidget->removeWidget(oldWelcome);
    oldWelcome->deleteLater();

    // --- 旧 Designer 数据页(page_5/6/7)整体废弃，改由代码构建 ---
    // （QStackedWidget 会隐藏非当前页，拆出单独页面会残留隐藏状态导致内容不可见）
    ui.stackedWidget_2->hide();
    ui.stackedWidget_2->deleteLater();

    // --- 「主要目标参数」页从参数栈拆出，改放到「仿真概览」页作为必设参数 ---
    QWidget* mainParamPage = ui.stackedWidget->widget(0);
    ui.stackedWidget->removeWidget(mainParamPage);
    // ui.stackedWidget 现为: 0=电压参数, 1=其他参数

    // 参数行构建器：名称 | 数值 | 单位，数值 label 存入 m_val 供刷新
    // symColor 有效时，把名称里最后一个空格之后的部分（符号）用该颜色显示
    auto addParamRow = [this](QGridLayout* g, int row, const QString& name,
                              const QString& key, const QString& unit,
                              const char* symColor = nullptr) {
        auto* n = new QLabel;
        n->setObjectName("paramName");
        if (symColor && name.contains(QLatin1Char(' '))) {
            const int sp = name.lastIndexOf(QLatin1Char(' '));
            n->setTextFormat(Qt::RichText);
            n->setText(QStringLiteral("%1 <span style=\"color:%2; font-weight:600;\">%3</span>")
                           .arg(name.left(sp).toHtmlEscaped(),
                                QString::fromLatin1(symColor),
                                name.mid(sp + 1).toHtmlEscaped()));
        } else {
            n->setText(name);
        }
        auto* v = new QLabel("—");
        v->setObjectName("paramValue");
        v->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        g->addWidget(n, row, 0);
        g->addWidget(v, row, 1);
        if (!unit.isEmpty()) {
            auto* u = new QLabel(unit);
            u->setObjectName("paramUnit");
            g->addWidget(u, row, 2);
        }
        m_val.insert(key, v);
    };

    // =============================================================
    // 2. 侧边栏
    // =============================================================
    auto* sidebar = new QWidget(cw);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(230);

    auto* sv = new QVBoxLayout(sidebar);
    sv->setContentsMargins(14, 28, 14, 14);
    sv->setSpacing(6);

    auto* logo = new QLabel("行波管自动化仿真", sidebar);
    logo->setObjectName("logoTitle");
    auto* logoSub = new QLabel("TAUAUTO · 设计平台", sidebar);
    logoSub->setObjectName("logoSub");

    m_navList = new QListWidget(sidebar);
    m_navList->setObjectName("navList");
    m_navList->setFrameShape(QFrame::NoFrame);
    for (const QString& t : { QString::fromUtf8("仿真概览"),
                              QString::fromUtf8("可选参数"),
                              QString::fromUtf8("跳变设置"),
                              QString::fromUtf8("单周期色散结构"),
                              QString::fromUtf8("实时色散图"),
                              QString::fromUtf8("管长 · 截断 · 衰减"),
                              QString::fromUtf8("输出功率扫频"),
                              QString::fromUtf8("历史记录") }) {
        m_navList->addItem(t);
    }
    m_navList->setCurrentRow(0);

    auto* version = new QLabel("v1.0 · Qt 6", sidebar);
    version->setObjectName("versionLabel");

    sv->addWidget(logo);
    sv->addWidget(logoSub);
    sv->addSpacing(18);
    sv->addWidget(m_navList, 1);
    sv->addWidget(version);

    // =============================================================
    // 3. 主内容区导航栈
    // =============================================================
    m_navStack = new QStackedWidget;

    // ---------- 页 0：仿真概览 ----------
    auto* overview = new QWidget;
    auto* ov = new QVBoxLayout(overview);
    ov->setContentsMargins(0, 0, 0, 0);
    ov->setSpacing(14);

    auto* ovTitle = new QLabel("仿真概览");
    ovTitle->setObjectName("pageTitle");
    auto* ovSub = new QLabel("必设参数为行波管工作条件；电压扫描与其他参数可在左侧「可选参数」中调整。");
    ovSub->setObjectName("pageSubtitle");

    // ----- 必设参数卡片（原「主要目标参数」页） -----
    auto* reqCard = new QGroupBox("必设参数");
    auto* reqLay  = new QVBoxLayout(reqCard);
    reqLay->setContentsMargins(12, 18, 12, 6);

    ui.label_11->hide();     // 原 20pt 下划线大标题，由卡片标题替代

    // 清空 Designer 的垂直布局（只摘 item、不删控件），改成「名称 + 输入框」双列排布
    if (QLayout* oldLay = mainParamPage->layout()) {
        while (QLayoutItem* item = oldLay->takeAt(0))
            delete item;
        delete oldLay;
    }
    auto* fg = new QGridLayout(mainParamPage);
    fg->setContentsMargins(0, 0, 0, 0);
    fg->setHorizontalSpacing(10);
    fg->setVerticalSpacing(10);

    auto addField = [&](int row, int col, QLabel* lab, QLineEdit* edit,
                        const QString& text, const QString& ph) {
        lab->setText(text);
        lab->setObjectName("fieldLabel");
        edit->setPlaceholderText(ph);
        edit->setMinimumHeight(34);
        fg->addWidget(lab,  row, col * 2);
        fg->addWidget(edit, row, col * 2 + 1);
    };
    // 必设参数默认为空，需用户自行填写（开始计算前会校验）
    addField(0, 0, ui.label_3, ui.lineEdit_3, QStringLiteral("最小频率 (GHz)"), QString());
    addField(0, 1, ui.label_4, ui.lineEdit_4, QStringLiteral("最大频率 (GHz)"), QString());
    addField(1, 0, ui.label_5, ui.lineEdit_5, QStringLiteral("电压 (V)"),       QString());
    addField(1, 1, ui.label_6, ui.lineEdit_6, QStringLiteral("输出功率 (W)"),   QString());
    addField(2, 0, ui.label_7, ui.lineEdit_7, QStringLiteral("增益 (dB)"),      QString());
    fg->setColumnStretch(1, 1);
    fg->setColumnStretch(3, 1);

    reqLay->addWidget(mainParamPage);
    mainParamPage->show();   // removeWidget 会残留隐藏状态，必须显式恢复

    ui.pushButton->setParent(overview);
    ui.pushButton->setObjectName("primaryBtn");
    ui.pushButton->setMinimumHeight(52);
    ui.pushButton->setCursor(Qt::PointingHandCursor);

    ui.groupBox->setParent(overview);
    ui.groupBox->setTitle("计算进程");
    auto* gl = new QVBoxLayout(ui.groupBox);
    gl->setContentsMargins(14, 20, 14, 12);

    m_progressLabel = new QLabel;
    m_progressLabel->setObjectName("progressLabel");
    m_progressLabel->setFont(QFont("Microsoft YaHei", 11));
    m_progressLabel->setWordWrap(true);
    m_progressLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_progressLabel->setText("等待仿真开始...");
    gl->addWidget(m_progressLabel, 1);

    // ----- 跳变策略卡片（当前只有「是否」，预留多策略扩展） -----
    auto* jumpCard = new QGroupBox("跳变策略");
    auto* jl = new QVBoxLayout(jumpCard);
    jl->setContentsMargins(12, 18, 12, 10);
    jl->setSpacing(8);

    auto* jumpRow = new QHBoxLayout;
    jumpRow->setSpacing(12);

    auto* jumpName = new QLabel("优化方式");
    jumpName->setObjectName("fieldLabel");
    m_jumpCombo = new QComboBox;
    m_jumpCombo->addItem("不执行跳变优化", 0);
    m_jumpCombo->addItem("单跳变优化", 1);
    m_jumpCombo->setCurrentIndex(0);   // 默认不跳变：先出均匀管结果，跳变需手动选
    m_jumpCombo->setMinimumHeight(34);
    m_jumpCombo->setMinimumWidth(240);

    jumpRow->addWidget(jumpName);
    jumpRow->addWidget(m_jumpCombo);
    jumpRow->addStretch(1);
    jl->addLayout(jumpRow);

    auto* jumpHint = new QLabel("均匀管扫频完成后是否继续跳变优化（后续可扩展为多策略选择）");
    jumpHint->setObjectName("paramUnit");
    jl->addWidget(jumpHint);

    ov->addWidget(ovTitle);
    ov->addWidget(ovSub);
    ov->addWidget(reqCard);
    ov->addWidget(jumpCard);
    ov->addWidget(ui.pushButton);
    ov->addWidget(ui.groupBox, 1);

    m_navStack->insertWidget(0, overview);

    // ---------- 页 1：可选参数（分段切换 + 两个参数页） ----------
    auto* paramPage = new QWidget;
    auto* pv = new QVBoxLayout(paramPage);
    pv->setContentsMargins(0, 0, 0, 0);
    pv->setSpacing(14);

    auto* pTitle = new QLabel("可选参数");
    pTitle->setObjectName("pageTitle");
    auto* pSub = new QLabel("以下为可改参数（可选）：电压扫描范围与性能曲线采样设置，保持默认即可运行。");
    pSub->setObjectName("pageSubtitle");
    pv->addWidget(pTitle);
    pv->addWidget(pSub);

    auto* tabRow = new QHBoxLayout;
    tabRow->setSpacing(10);
    auto* tabGroup = new QButtonGroup(this);
    const QStringList tabs = { "电压参数", "其他参数" };
    for (int i = 0; i < tabs.size(); ++i) {
        auto* b = new QPushButton(tabs[i], paramPage);
        b->setCheckable(true);
        b->setObjectName("tabBtn");
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(38);
        tabGroup->addButton(b, i);
        tabRow->addWidget(b, 1);
    }
    tabGroup->button(0)->setChecked(true);
    pv->addLayout(tabRow);

    ui.stackedWidget->setParent(paramPage);
    pv->addWidget(ui.stackedWidget, 1);

    // Designer 子页布局没有底部 stretch，内容区变高后控件会被拉开，补一个
    for (int i = 0; i < ui.stackedWidget->count(); ++i) {
        if (auto* box = qobject_cast<QBoxLayout*>(ui.stackedWidget->widget(i)->layout()))
            box->addStretch(1);
    }

    m_navStack->insertWidget(1, paramPage);

    connect(tabGroup, &QButtonGroup::idClicked, this, [this](int id) {
        ui.stackedWidget->setCurrentIndex(id);
    });
    connect(ui.stackedWidget, &QStackedWidget::currentChanged, this, [tabGroup](int idx) {
        if (auto* b = tabGroup->button(idx)) b->setChecked(true);
    });

    // ---------- 页 2：跳变设置（单跳变方案列表） ----------
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(14);

        auto* t = new QLabel("跳变设置");
        t->setObjectName("pageTitle");
        l->addWidget(t);

        auto* hint = new QLabel(
            "每个方案 = 一组跳变点位置（速度曲线上的取点序号 0–19），可添加多个方案参与评分比较；"
            "图片序列号按添加顺序自动生成，对应 tiaobian_try 下的 sweep_data_N / sweep_plot_N");
        hint->setObjectName("pageSubtitle");
        hint->setWordWrap(true);
        l->addWidget(hint);

        auto* bar = new QHBoxLayout;
        bar->setSpacing(12);
        auto* addBtn = new QPushButton("＋ 新增跳变方案");
        addBtn->setObjectName("ghostBtn");
        addBtn->setCursor(Qt::PointingHandCursor);
        addBtn->setMinimumHeight(38);
        connect(addBtn, &QPushButton::clicked, this, [this]() { addJumpSchemeRow(); });

        m_jumpCountLabel = new QLabel;
        m_jumpCountLabel->setObjectName("paramUnit");
        bar->addWidget(addBtn);
        bar->addWidget(m_jumpCountLabel, 1);
        l->addLayout(bar);

        auto* scroll = new QScrollArea;
        scroll->setObjectName("schemeScroll");
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        m_jumpHost = new QWidget(scroll);
        m_jumpLayout = new QVBoxLayout(m_jumpHost);
        m_jumpLayout->setContentsMargins(0, 0, 0, 0);
        m_jumpLayout->setSpacing(10);

        m_jumpEmptyHint = new QLabel("尚未添加跳变方案\n点击上方「＋ 新增跳变方案」开始配置");
        m_jumpEmptyHint->setObjectName("emptyHint");
        m_jumpEmptyHint->setAlignment(Qt::AlignCenter);
        m_jumpEmptyHint->setMinimumHeight(160);
        m_jumpLayout->addWidget(m_jumpEmptyHint);
        m_jumpLayout->addStretch(1);

        scroll->setWidget(m_jumpHost);
        l->addWidget(scroll, 1);

        auto* note = new QLabel(
            "跳变点用逗号或空格分隔，例如 2,8,15,19；跳变策略选「不执行跳变优化」时本页不参与计算。");
        note->setObjectName("paramUnit");
        note->setWordWrap(true);
        l->addWidget(note);

        renumberJumpRows();
        m_navStack->insertWidget(2, w);
    }

    // ---------- 页 3：单周期色散结构（截面视图 + 参数卡片） ----------
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(14);

        auto* t = new QLabel("单周期色散结构");
        t->setObjectName("pageTitle");
        l->addWidget(t);

        auto* hint = new QLabel("截面与单周期侧视均按真实比例绘制，数值随优化迭代实时更新（单位：mm）");
        hint->setObjectName("pageSubtitle");
        l->addWidget(hint);

        auto* row = new QHBoxLayout;
        row->setSpacing(16);

        auto* leftCol = new QVBoxLayout;
        leftCol->setSpacing(14);
        m_sectionView = new CrossSectionView(w);
        leftCol->addWidget(m_sectionView, 1);
        m_singleView = new SinglePeriodView(w);
        leftCol->addWidget(m_singleView, 0);
        row->addLayout(leftCol, 3);

        auto* card = new QGroupBox("结构参数");
        card->setMinimumWidth(280);
        auto* g = new QGridLayout(card);
        g->setVerticalSpacing(10);
        g->setHorizontalSpacing(18);
        addParamRow(g, 0, "螺旋线内半径 Ra", "Ra", "mm", SectionColor::Ra);
        addParamRow(g, 1, "螺旋线外半径 Rb", "Rb", "mm", SectionColor::Rb);
        addParamRow(g, 2, "螺旋线线宽 del",  "del", "mm");
        addParamRow(g, 3, "螺距 L",         "L",  "mm");
        addParamRow(g, 4, "屏蔽壳内半径 Rc", "Rc", "mm", SectionColor::Rc);
        addParamRow(g, 5, "翼片内半径 Rg",   "Rg", "mm", SectionColor::Rg);
        addParamRow(g, 6, "翼片圆心角 fir", "angle", "°");
        g->setColumnStretch(0, 3);
        g->setColumnStretch(1, 2);
        g->setColumnStretch(2, 0);
        row->addWidget(card, 2);

        l->addLayout(row, 1);

        m_navStack->insertWidget(3, w);
    }

    // ---------- 页 4：实时色散图（频率-相速 / 频率-阻抗，读 output.txt） ----------
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(14);

        auto* t = new QLabel("实时色散图");
        t->setObjectName("pageTitle");
        l->addWidget(t);

        auto* hint = new QLabel("数据来自 TAUAUTO 输出的色散数据（output.txt），随优化迭代实时刷新");
        hint->setObjectName("pageSubtitle");
        l->addWidget(hint);

        auto* col = new QVBoxLayout;
        col->setSpacing(14);
        m_vpChart = new DispersionChartView(QStringLiteral("相速 vp — 频率"),
                                            QStringLiteral("相速 vp"), QColor(0x00, 0xC8, 0xD7), w);
        m_kcChart = new DispersionChartView(QStringLiteral("耦合阻抗 kc — 频率"),
                                            QStringLiteral("阻抗 kc"), QColor(0xFF, 0xC5, 0x3D), w);
        col->addWidget(m_vpChart, 1);
        col->addWidget(m_kcChart, 1);
        l->addLayout(col, 1);

        m_navStack->insertWidget(4, w);
    }

    // ---------- 页 5：管长 · 截断 · 衰减（侧视图 + 参数卡片） ----------
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(14);

        auto* t = new QLabel("管长 · 截断 · 衰减");
        t->setObjectName("pageTitle");
        l->addWidget(t);

        auto* hint = new QLabel("侧视图横轴为真实管长比例，纵轴为示意高度；A~D 均为距管口的距离");
        hint->setObjectName("pageSubtitle");
        l->addWidget(hint);

        m_sideView = new TubeSideView(w);
        l->addWidget(m_sideView);

        // 基本信息 / 截断位置 —— 并排
        auto* row = new QHBoxLayout;
        row->setSpacing(16);

        auto* card1 = new QGroupBox("基本信息");
        auto* g1 = new QGridLayout(card1);
        g1->setVerticalSpacing(10);
        g1->setHorizontalSpacing(18);
        addParamRow(g1, 0, "管长",     "tubeLen", "mm");
        addParamRow(g1, 1, "最佳电压", "bestV",   "V");
        addParamRow(g1, 2, "管型",     "tubeType", "段");
        g1->setColumnStretch(0, 3);
        g1->setColumnStretch(1, 2);
        g1->setColumnStretch(2, 0);
        row->addWidget(card1, 1);

        auto* card2 = new QGroupBox("截断位置");
        auto* g2 = new QGridLayout(card2);
        g2->setVerticalSpacing(10);
        g2->setHorizontalSpacing(18);
        addParamRow(g2, 0, "截断一位置", "cut1", "mm");
        addParamRow(g2, 1, "截断二位置", "cut2", "mm");
        g2->setColumnStretch(0, 3);
        g2->setColumnStretch(1, 2);
        g2->setColumnStretch(2, 0);
        row->addWidget(card2, 1);

        l->addLayout(row);

        // 衰减与截断距离参数：A–B / C–D 为衰减段，B–C 为截断区
        auto* card3 = new QGroupBox("衰减与截断距离（距管口）");
        auto* g3 = new QGridLayout(card3);
        g3->setVerticalSpacing(10);
        g3->setHorizontalSpacing(24);
        for (int c = 0; c < 4; ++c) {
            auto* h = new QLabel(QChar('A' + c));
            h->setObjectName("paramUnit");
            h->setAlignment(Qt::AlignCenter);
            g3->addWidget(h, 0, c + 1);
        }
        const QStringList attNames = { "截断处一", "截断处二" };
        for (int r = 0; r < 2; ++r) {
            auto* n = new QLabel(attNames[r]);
            n->setObjectName("paramName");
            g3->addWidget(n, r + 1, 0);
            for (int c = 0; c < 4; ++c) {
                auto* v = new QLabel("—");
                v->setObjectName("paramValue");
                v->setAlignment(Qt::AlignCenter);
                g3->addWidget(v, r + 1, c + 1);
                m_val.insert(QString("%1%2").arg(r == 0 ? "att1" : "att2")
                                           .arg(QChar('A' + c)), v);
            }
        }
        auto* caption = new QLabel("A–B 第一段衰减（截断前）　｜　B–C 截断区　｜　C–D 第二段衰减（截断后）");
        caption->setObjectName("paramUnit");
        g3->addWidget(caption, 3, 0, 1, 5);
        g3->setColumnStretch(0, 2);
        for (int c = 1; c <= 4; ++c) g3->setColumnStretch(c, 1);
        l->addWidget(card3);

        l->addStretch(1);

        m_navStack->insertWidget(5, w);
    }

    // ---------- 页 6：输出功率扫频（均匀管曲线 + 跳变数据文件夹） ----------
    {
        auto* w = new QWidget;
        auto* l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(14);

        auto* t = new QLabel("输出功率扫频");
        t->setObjectName("pageTitle");
        l->addWidget(t);

        auto* hint = new QLabel(
            "上排为均匀管（无跳变，sweep_data_0）；下排通过右侧选择框切换各条跳变结果"
            "（sweep_data_N），选项标注其对应的跳变方案");
        hint->setObjectName("pageSubtitle");
        hint->setWordWrap(true);
        l->addWidget(hint);

        // 一行 = 一个算例：左侧增益、右侧输出功率，x 轴均为频率
        // 标题前的圆点用该行增益曲线的颜色，便于和图例对应
        auto makeSweepRow = [&](const QString& caption, const QColor& dotColor,
                                const QColor& gainColor, const QColor& powerColor,
                                const QString& emptyText,
                                DispersionChartView** gainOut,
                                DispersionChartView** powerOut,
                                QLabel** captionOut = nullptr,
                                QWidget* headerExtra = nullptr) -> QWidget*
        {
            auto* box = new QWidget;
            auto* v = new QVBoxLayout(box);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(6);

            auto* head = new QHBoxLayout;
            head->setSpacing(8);
            auto* dot = new QLabel;
            dot->setFixedSize(8, 8);
            dot->setStyleSheet(QString("background:%1;border-radius:4px;").arg(dotColor.name()));
            auto* cap = new QLabel(caption);
            cap->setStyleSheet("color:#B6C0CF;font-size:11pt;font-weight:600;");
            head->addWidget(dot);
            head->addWidget(cap);
            head->addStretch(1);
            if (headerExtra) head->addWidget(headerExtra);
            if (captionOut) *captionOut = cap;
            v->addLayout(head);

            auto* charts = new QHBoxLayout;
            charts->setSpacing(16);
            auto* g = new DispersionChartView(QStringLiteral("增益 — 频率"),
                                              QStringLiteral("增益 (dB)"), gainColor, box);
            auto* pw = new DispersionChartView(QStringLiteral("输出功率 — 频率"),
                                               QStringLiteral("输出功率 (W)"), powerColor, box);
            g->setEmptyText(emptyText);
            pw->setEmptyText(emptyText);
            charts->addWidget(g, 1);
            charts->addWidget(pw, 1);
            v->addLayout(charts, 1);

            *gainOut = g;
            *powerOut = pw;
            return box;
        };

        // 跳变序列选择框：列出 tiaobian_try 下所有 sweep_data_N，选项标注对应跳变方案
        m_sweepCombo = new QComboBox;
        m_sweepCombo->setObjectName("sweepCombo");
        m_sweepCombo->setMinimumHeight(32);
        m_sweepCombo->setMinimumWidth(320);
        m_sweepCombo->setMaximumWidth(560);
        m_sweepCombo->addItem(QStringLiteral("尚无跳变数据"), 0);
        m_sweepCombo->setEnabled(false);
        m_sweepCombo->setToolTip(QStringLiteral("选择要查看的跳变结果序列（对应「跳变设置」页的方案）"));
        connect(m_sweepCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) {
            const int sel = m_sweepCombo ? m_sweepCombo->currentData().toInt() : 0;
            if (sel == m_sweepSel) return;
            m_sweepSel = sel;
            m_sweepStamp1 = QDateTime();   // 切换序列：强制重读文件
            refreshSweepCharts();
        });

        // 选择框下方：显示评分得到的最优方案编号
        m_sweepBestLabel = new QLabel(QStringLiteral("最优方案：—"));
        m_sweepBestLabel->setObjectName("sweepBestLabel");
        m_sweepBestLabel->setStyleSheet("color:#FFC53D;font-size:10pt;font-weight:600;");
        m_sweepBestLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* jumpHeadRight = new QWidget;
        auto* jhr = new QVBoxLayout(jumpHeadRight);
        jhr->setContentsMargins(0, 0, 0, 0);
        jhr->setSpacing(4);
        jhr->addWidget(m_sweepCombo);
        jhr->addWidget(m_sweepBestLabel);

        // 上：均匀管（无跳变）
        l->addWidget(makeSweepRow(
            QStringLiteral("均匀管（无跳变） · sweep_data_0.txt"),
            QColor(0x00, 0xC8, 0xD7), QColor(0x00, 0xC8, 0xD7), QColor(0xFF, 0xC5, 0x3D),
            QStringLiteral("暂无数据\n运行仿真后自动加载"),
            &m_gainChart, &m_powerChart), 1);

        // 下：跳变结果（由选择框切换具体序列）
        l->addWidget(makeSweepRow(
            QStringLiteral("跳变结果（未生成）"),
            QColor(0xA7, 0x8B, 0xFA), QColor(0xA7, 0x8B, 0xFA), QColor(0x3D, 0xD6, 0x8C),
            QStringLiteral("尚未生成跳变数据\n在「跳变设置」页配置方案并运行后自动加载"),
            &m_gainChart1, &m_powerChart1, &m_sweepJumpCap, jumpHeadRight), 1);

        // 底部：打开跳变数据文件夹 + 数据状态
        auto* bar = new QHBoxLayout;
        bar->setSpacing(12);

        auto* openBtn = new QPushButton("打开跳变数据文件夹");
        openBtn->setObjectName("ghostBtn");
        openBtn->setCursor(Qt::PointingHandCursor);
        openBtn->setMinimumHeight(38);
        connect(openBtn, &QPushButton::clicked, this, []() {
            const QString dir = projectRoot()
                + QStringLiteral("/TAUAUTO/SESAN1/SESAN/tiaobian_try");
            QDir().mkpath(dir);   // 还没跑过仿真时目录可能不存在
            QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
        });

        m_sweepHint = new QLabel("尚无扫频数据");
        m_sweepHint->setObjectName("paramUnit");

        bar->addWidget(openBtn);
        bar->addWidget(m_sweepHint, 1);
        l->addLayout(bar);

        m_navStack->insertWidget(6, w);
    }

    // ---------- 页 7：历史记录（SQLite 结果库） ----------
    {
        m_db = new SimDatabase;
        QString dbErr;
        const QString dbPath = QCoreApplication::applicationDirPath()
                             + QStringLiteral("/guagua.db");
        if (!m_db->open(dbPath, &dbErr)) {
            qWarning() << "[db] 打开失败:" << dbErr;
        }
        else if (const int n = m_db->repairTruncationFromSnapshots(); n > 0) {
            // 旧解析器把「截断」写成了 0，这里用快照原文补回来
            qInfo() << "[db] 已用快照补全" << n << "条记录的截断区间";
        }

        m_history = new HistoryPage(m_db);
        m_navStack->insertWidget(7, m_history);
    }

    // =============================================================
    // 4. 主布局：侧边栏 + 内容区
    // =============================================================
    auto* content = new QWidget(cw);
    auto* cl = new QVBoxLayout(content);
    cl->setContentsMargins(26, 22, 26, 14);
    cl->addWidget(m_navStack);

    auto* root = new QHBoxLayout(cw);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(sidebar);
    root->addWidget(content, 1);

    // =============================================================
    // 5. 导航联动（侧边栏 <-> 内容区）
    // =============================================================
    connect(m_navList, &QListWidget::currentRowChanged,
            m_navStack, &QStackedWidget::setCurrentIndex);

    // 顶部菜单动作 → 跳转到对应导航页（保留菜单可用性）
    // 主要目标参数已移到「仿真概览」页的必设参数卡片里
    connect(ui.action1, &QAction::triggered, this, [this]() {
        m_navList->setCurrentRow(0);
    });
    connect(ui.action2, &QAction::triggered, this, [this]() {
        m_navList->setCurrentRow(1);
        ui.stackedWidget->setCurrentIndex(0);   // 电压参数
    });
    connect(ui.action, &QAction::triggered, this, [this]() {
        m_navList->setCurrentRow(1);
        ui.stackedWidget->setCurrentIndex(1);   // 其他参数
    });
    connect(ui.action12, &QAction::triggered, this, [this]() {
        m_navList->setCurrentRow(3);   // 单周期色散结构
    });
    connect(ui.action11, &QAction::triggered, this, [this]() {
        m_navList->setCurrentRow(5);   // 管长 · 截断 · 衰减
    });

    // 启动时若 output.txt 已有历史数据，先加载一次色散曲线
    if (m_vpChart && m_kcChart) {
        // 必设参数里的最小/最大频率 → 图上工作频带高亮（编辑即时生效）
        auto syncBand = [this]() {
            const double fmin = ui.lineEdit_3->text().toDouble();
            const double fmax = ui.lineEdit_4->text().toDouble();
            m_vpChart->setFreqRange(fmin, fmax);
            m_kcChart->setFreqRange(fmin, fmax);
        };
        syncBand();
        connect(ui.lineEdit_3, &QLineEdit::textChanged, this, [syncBand](const QString&) { syncBand(); });
        connect(ui.lineEdit_4, &QLineEdit::textChanged, this, [syncBand](const QString&) { syncBand(); });

        QFileInfo fi(outputTxtPath());
        if (fi.exists()) {
            m_outTxtStamp = fi.lastModified();
            QVector<QPointF> vpPts, kcPts;
            loadDispersion(vpPts, kcPts);
            if (!vpPts.isEmpty()) {
                m_vpChart->setData(vpPts);
                m_kcChart->setData(kcPts);
            }
        }
    }

    // Start button
    connect(ui.pushButton, &QPushButton::clicked, this, &guagua::onStartClicked);

    // Poll timer: read simProgress every 200ms and refresh labels
    m_pollTimer = new QTimer(this);
    connect(m_pollTimer, &QTimer::timeout, this, &guagua::pollProgress);

    // 结果库：1s 轮询 gain_data.txt，一有更新就快照 + 入库
    m_dbTimer = new QTimer(this);
    m_dbTimer->setInterval(1000);
    connect(m_dbTimer, &QTimer::timeout, this, &guagua::checkGainData);
    m_dbTimer->start();
    checkGainData();      // 启动先收一次（sha 去重，重复启动不会重复入库）

    refreshSweepCharts(); // 启动时先显示上一次的扫频曲线
}

guagua::~guagua()
{}

// ====================== 跳变设置页（页 2）：方案行增删 ======================
void guagua::addJumpSchemeRow()
{
    if (!m_jumpLayout || !m_jumpHost) return;

    auto* box = new QFrame(m_jumpHost);
    box->setObjectName("schemeRow");
    auto* h = new QHBoxLayout(box);
    h->setContentsMargins(12, 8, 12, 8);
    h->setSpacing(12);

    auto* name = new QLabel;
    name->setObjectName("paramName");
    name->setMinimumWidth(62);

    auto* seq = new QLabel;
    seq->setObjectName("paramUnit");
    seq->setMinimumWidth(84);

    auto* edit = new QLineEdit;
    edit->setPlaceholderText(QStringLiteral("例如 2,8,15,19"));
    edit->setMinimumHeight(34);

    auto* del = new QPushButton("删除");
    del->setObjectName("delBtn");
    del->setCursor(Qt::PointingHandCursor);
    del->setMinimumHeight(34);

    h->addWidget(name);
    h->addWidget(seq);
    h->addWidget(edit, 1);
    h->addWidget(del);

    JumpSchemeRow row;
    row.box = box;
    row.nameLabel = name;
    row.seqLabel = seq;
    row.edit = edit;
    m_jumpRows.append(row);

    // 插在末尾的 stretch 之前，保证方案行从上往下排列
    m_jumpLayout->insertWidget(m_jumpLayout->count() - 1, box);

    connect(del, &QPushButton::clicked, this, [this, box]() {
        removeJumpSchemeRow(box);
    });

    renumberJumpRows();
    edit->setFocus();
}

void guagua::removeJumpSchemeRow(QWidget* box)
{
    if (!m_jumpLayout) return;
    for (int i = 0; i < m_jumpRows.size(); ++i) {
        if (m_jumpRows[i].box == box) {
            m_jumpRows.removeAt(i);
            break;
        }
    }
    m_jumpLayout->removeWidget(box);
    box->deleteLater();
    renumberJumpRows();
}

// 方案名与图片序列号按当前顺序重排（删除中间行后自动补位）
void guagua::renumberJumpRows()
{
    for (int i = 0; i < m_jumpRows.size(); ++i) {
        m_jumpRows[i].nameLabel->setText(QStringLiteral("方案 %1").arg(i + 1));
        m_jumpRows[i].seqLabel->setText(QStringLiteral("图片序列 %1").arg(i + 1));
    }
    if (m_jumpCountLabel) {
        m_jumpCountLabel->setText(m_jumpRows.isEmpty()
            ? QStringLiteral("尚未添加跳变方案")
            : QStringLiteral("已配置 %1 个方案").arg(m_jumpRows.size()));
    }
    if (m_jumpEmptyHint)
        m_jumpEmptyHint->setVisible(m_jumpRows.isEmpty());
}

void guagua::onStartClicked()
{
    if (m_worker && m_worker->isRunning()) {
        QMessageBox::information(this, "提示", "仿真已在运行中");
        return;
    }

    // ---- 必设参数校验（主要目标参数已提到概览页，未填不允许启动） ----
    QLineEdit* reqEdits[]  = { ui.lineEdit_3, ui.lineEdit_4, ui.lineEdit_5, ui.lineEdit_6, ui.lineEdit_7 };
    const char* reqNames[] = { "最小频率", "最大频率", "电压", "输出功率", "增益" };
    QStringList missing;
    for (int i = 0; i < 5; ++i) {
        if (reqEdits[i]->text().trimmed().isEmpty())
            missing << QString::fromUtf8(reqNames[i]);
    }
    if (!missing.isEmpty()) {
        m_navList->setCurrentRow(0);
        QMessageBox::warning(this, QStringLiteral("必设参数未填写"),
            QStringLiteral("请先在「仿真概览 → 必设参数」中填写：\n\n%1")
                .arg(missing.join(QStringLiteral("、"))));
        return;
    }

    // ---- Read params from UI into struct ----
    SimulationParams p;

    // 跳变策略（界面选择，替代原仿真中途的弹窗询问）
    p.jumpMode = m_jumpCombo ? m_jumpCombo->currentData().toInt() : 0;   // 兜底：不跳变

    // 跳变方案（跳变设置页，页 2）：仅单跳变模式要求配置
    p.jumpTasks.clear();
    if (p.jumpMode == 1) {
        if (m_jumpRows.isEmpty()) {
            m_navList->setCurrentRow(2);
            QMessageBox::warning(this, QStringLiteral("缺少跳变方案"),
                QStringLiteral("已选择「单跳变优化」，请先在「跳变设置」页添加至少一个跳变方案。"));
            return;
        }
        for (int i = 0; i < m_jumpRows.size(); ++i) {
            std::vector<int> pts;
            QString err;
            if (!parseJumpPoints(m_jumpRows[i].edit->text(), pts, &err)) {
                m_navList->setCurrentRow(2);
                m_jumpRows[i].edit->setFocus();
                QMessageBox::warning(this, QStringLiteral("跳变方案有误"),
                    QStringLiteral("方案 %1：%2").arg(i + 1).arg(err));
                return;
            }
            p.jumpTasks.push_back(pts);
        }
    }

    // Tube working params — 必设参数（现位于仿真概览页）
    p.minfre = ui.lineEdit_3->text().toDouble();
    p.maxfre = ui.lineEdit_4->text().toDouble();
    p.V      = ui.lineEdit_5->text().toDouble();
    p.Pout   = ui.lineEdit_6->text().toDouble();
    p.Gain   = ui.lineEdit_7->text().toDouble();

    // Best voltage sweep params (page index 2)
    p.Vjiange     = ui.lineEdit->text().toDouble();
    p.Vcha        = ui.lineEdit_2->text().toDouble();
    p.V_change    = ui.lineEdit_8->text().toDouble();

    // Other settings (page index 3)
    p.com_fmin    = ui.lineEdit_9->text().toDouble();
    p.hf          = ui.lineEdit_10->text().toDouble();
    p.sweep_point = ui.lineEdit_11->text().toDouble();

    // ---- 清掉上一次仿真的跳变数据，避免旧 sweep_data_N / 旧曲线残留 ----
    {
        const QString sesanDir = projectRoot() + QStringLiteral("/TAUAUTO/SESAN1/SESAN");
        const QString jumpDir  = sesanDir + QStringLiteral("/tiaobian_try");
        QDir jd(jumpDir);
        if (jd.exists()) {
            const QStringList oldFiles = jd.entryList(QDir::Files | QDir::Hidden | QDir::System);
            for (const QString& name : oldFiles)
                jd.remove(name);
        }
        QFile::remove(sesanDir + QStringLiteral("/jump_point.txt"));

        // 同步清空扫频页状态：旧曲线、选择框、最优方案标注
        m_sweepStamp = QDateTime();
        m_sweepStamp1 = QDateTime();
        m_sweepN0 = 0;
        m_sweepN1 = 0;
        m_f0Min = m_f0Max = 0.0;
        m_f1Min = m_f1Max = 0.0;
        m_sweepSel = 0;
        m_sweepComboSig.clear();
        if (m_gainChart)   m_gainChart->setData(QVector<QPointF>());
        if (m_powerChart)  m_powerChart->setData(QVector<QPointF>());
        if (m_gainChart1)  m_gainChart1->setData(QVector<QPointF>());
        if (m_powerChart1) m_powerChart1->setData(QVector<QPointF>());
        if (m_sweepCombo) {
            const QSignalBlocker block(m_sweepCombo);
            m_sweepCombo->clear();
            m_sweepCombo->addItem(QStringLiteral("尚无跳变数据"), 0);
            m_sweepCombo->setEnabled(false);
        }
        if (m_sweepBestLabel) {
            m_sweepBestLabel->setText(QStringLiteral("最优方案：—"));
            m_sweepBestLabel->setToolTip(QString());
        }
        if (m_sweepJumpCap) m_sweepJumpCap->setText(QStringLiteral("跳变结果（未生成）"));
        if (m_sweepHint) m_sweepHint->setText(QStringLiteral("尚无扫频数据"));
    }

    // ---- Disable button, show progress ----
    ui.pushButton->setEnabled(false);
    ui.pushButton->setText("计算中...");

    // ---- Start polling timer ----
    m_pollTimer->start(200);

    // ---- Start background simulation thread ----
    m_worker = new SimulationThread(this);
    m_worker->setParams(p);
    connect(m_worker, &SimulationThread::finished, this, &guagua::onSimulationFinished);
    m_worker->start();
}

void guagua::onSimulationFinished(int result)
{
    m_pollTimer->stop();

    // Final poll to catch last values
    pollProgress();

    // 交付文件刚写完，立刻收一次（等定时器最多要 1s）
    checkGainData();

    ui.pushButton->setEnabled(true);
    ui.pushButton->setText("开始计算");

    if (result == 0) {
        QMessageBox::information(this, "完成", "仿真计算完成！\n结果文件已保存至 output 目录。");
    } else {
        QMessageBox::warning(this, "错误",
            QString("仿真异常退出 (返回值: %1)\n请检查日志。").arg(result));
    }
}

// ====================== 结果入库（gain_data.txt → SQLite） ======================
void guagua::checkGainData()
{
    if (!m_db || !m_db->isOpen()) return;

    const QString path = resolveGainDataPath();
    if (path.isEmpty()) return;

    QFileInfo fi(path);
    if (!fi.exists()) return;

    // 修改时间与大小都没动，说明内容没变，不必重复解析
    if (fi.lastModified() == m_gainStamp && fi.size() == m_gainSize) return;
    m_gainStamp = fi.lastModified();
    m_gainSize  = fi.size();

    const QString sha = fileSha256(path);
    if (sha.isEmpty()) return;
    if (m_db->hasSha(sha)) return;              // 同一份内容只入库一次

    const GainParseResult pr = readGainData(path);
    if (!pr.ok || !pr.record.valid()) {
        qWarning() << "[db] gain_data.txt 未就绪:"
                   << (pr.ok ? QStringLiteral("字段不全") : pr.error);
        return;
    }

    // 先快照再入库：文件是固定名，下一次计算会直接覆盖
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString snap  = QStringLiteral("%1/%2_%3.txt")
                              .arg(m_db->snapshotDir(), stamp, sha.left(8));
    const bool snapOk = QFile::copy(path, snap);

    bool existed = false;
    QString err;
    const int id = m_db->insertRun(pr.record, sha, snapOk ? snap : QString(), &existed, &err);
    if (id < 0) {
        qWarning() << "[db] 入库失败:" << err;
        if (snapOk) QFile::remove(snap);
        return;
    }
    if (existed) return;

    qInfo() << "[db] 已记录 run" << id << path;
    if (m_history) m_history->refresh();
}

// ====================== Real-time label updates ======================
void guagua::setVal(const QString& key, double v, int prec)
{
    if (!m_val.contains(key)) return;
    m_val[key]->setText(v > 0 ? QString::number(v, 'f', prec)
                              : QStringLiteral("—"));
}

// 读单个 sweep_data 文件并刷新对应两张曲线
// 文件格式：每行「频率(GHz) 增益(dB) 输出功率(W)」，由 TAUAUTO 的 plotWithPython 写入
// 返回频点数；文件打不开或点数不足（半截文件）返回 -1，此时不改动视图
int guagua::loadSweepFile(const QString& path, DispersionChartView* gainChart,
                          DispersionChartView* powerChart, double* fLo, double* fHi)
{
    if (!gainChart || !powerChart) return -1;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return -1;

    QVector<QPointF> gains, powers;
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QStringList tok = in.readLine().trimmed().split(
            QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (tok.size() < 3) continue;
        bool okF = false, okG = false, okP = false;
        const double fv = tok[0].toDouble(&okF);
        const double g  = tok[1].toDouble(&okG);
        const double pw = tok[2].toDouble(&okP);
        if (!okF || !okG || !okP) continue;
        gains.append(QPointF(fv, g));
        powers.append(QPointF(fv, pw));
    }
    if (gains.size() < 2) return -1;   // 半截文件：丢弃，保留旧曲线

    gainChart->setData(gains);
    powerChart->setData(powers);

    // 必设参数里的工作频段 → 图内高亮
    const double fmin = ui.lineEdit_3->text().toDouble();
    const double fmax = ui.lineEdit_4->text().toDouble();
    gainChart->setFreqRange(fmin, fmax);
    powerChart->setFreqRange(fmin, fmax);

    if (fLo || fHi) {   // 回传本文件实际覆盖的频率范围（取首个与末个采样点即可）
        double lo = gains.first().x(), hi = gains.first().x();
        for (const QPointF& d : gains) {
            lo = std::min(lo, d.x());
            hi = std::max(hi, d.x());
        }
        if (fLo) *fLo = lo;
        if (fHi) *fHi = hi;
    }

    return gains.size();
}

// 轮询 tiaobian_try/sweep_data_N：上排固定均匀管（0），下排按选择框显示所选跳变序列
// 目录里所有 sweep_data_N（N>=1）都会列进选择框；对应方案取自 jump_schemes.txt
void guagua::refreshSweepCharts()
{
    if (!m_gainChart || !m_powerChart) return;

    const QString dir = projectRoot()
        + QStringLiteral("/TAUAUTO/SESAN1/SESAN/tiaobian_try");
    bool changed = false;

    // ---- 1) 均匀管 sweep_data_0（固定上排）----
    {
        const QFileInfo fi(dir + QStringLiteral("/sweep_data_0.txt"));
        if (fi.exists() && fi.lastModified() != m_sweepStamp) {
            m_sweepStamp = fi.lastModified();
            const int n = loadSweepFile(fi.filePath(), m_gainChart, m_powerChart,
                                        &m_f0Min, &m_f0Max);
            if (n > 0) { m_sweepN0 = n; changed = true; }
        }
    }

    // ---- 2) 扫描目录中所有跳变序列 sweep_data_N（N >= 1）----
    QList<int> seqs;
    {
        static const QRegularExpression re(QStringLiteral("^sweep_data_(\\d+)\\.txt$"));
        const QStringList files = QDir(dir).entryList(
            QStringList() << QStringLiteral("sweep_data_*.txt"), QDir::Files);
        for (const QString& name : files) {
            const auto m = re.match(name);
            if (!m.hasMatch()) continue;
            const int n = m.captured(1).toInt();
            if (n >= 1 && !seqs.contains(n)) seqs.append(n);
        }
        std::sort(seqs.begin(), seqs.end());
    }

    // ---- 3) 读取方案对应关系（TAUAUTO 写出的 jump_schemes.txt）----
    //          每行：序列号|best 或 scheme|跳变点（逗号分隔）
    //          序列 N 始终对应第 N 个方案；best 仅标记哪一行是最优方案
    QHash<int, QString> schemePts;
    int bestSeq = 0;
    {
        QFile mf(dir + QStringLiteral("/jump_schemes.txt"));
        if (mf.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&mf);
            while (!in.atEnd()) {
                const QStringList tok = in.readLine().trimmed().split(
                    QLatin1Char('|'), Qt::KeepEmptyParts);
                if (tok.size() < 3) continue;
                bool ok = false;
                const int n = tok[0].toInt(&ok);
                if (!ok || n < 1) continue;
                if (tok[1].trimmed() == QLatin1String("best")) bestSeq = n;
                schemePts.insert(n, tok[2].trimmed());
            }
        }
    }
    // 映射文件缺失时回退到界面上「跳变设置」页当前填的方案（仅本次会话有效）
    auto schemePtsFor = [&](int n) -> QString {
        if (schemePts.contains(n) && !schemePts.value(n).trimmed().isEmpty())
            return schemePts.value(n).trimmed();
        if (n >= 1 && n <= int(m_jumpRows.size()) && m_jumpRows[n - 1].edit)
            return m_jumpRows[n - 1].edit->text().trimmed();
        return QString();
    };
    auto schemeDescFor = [&](int n) -> QString {
        const QString pts = schemePtsFor(n);
        if (pts.isEmpty()) return QString();
        return QStringLiteral("方案 %1：%2").arg(n).arg(pts);
    };

    // ---- 4) 重建选择框（仅当选项集合或方案文字变化时才重建）----
    if (m_sweepCombo) {
        QStringList labels;
        for (int n : seqs) {
            const QString d = schemeDescFor(n);
            labels << (d.isEmpty()
                       ? QStringLiteral("序列 %1").arg(n)
                       : QStringLiteral("序列 %1 · %2").arg(n).arg(d));
        }
        const QString sig = labels.join(QLatin1Char('\n'));
        if (sig != m_sweepComboSig) {
            m_sweepComboSig = sig;
            const QSignalBlocker block(m_sweepCombo);
            m_sweepCombo->clear();
            if (seqs.isEmpty()) {
                m_sweepCombo->addItem(QStringLiteral("尚无跳变数据"), 0);
                m_sweepCombo->setEnabled(false);
                m_sweepSel = 0;
            } else {
                for (int i = 0; i < seqs.size(); ++i)
                    m_sweepCombo->addItem(labels[i], seqs[i]);
                m_sweepCombo->setEnabled(true);
                int idx = seqs.indexOf(m_sweepSel);
                if (idx < 0) {
                    idx = 0;
                    m_sweepSel = seqs.first();
                    m_sweepStamp1 = QDateTime();   // 新选中序列，强制重读
                }
                m_sweepCombo->setCurrentIndex(idx);
            }
        }
    }

    // ---- 5) 读取当前所选跳变序列（下排）----
    auto clearJumpCharts = [&]() {
        m_sweepN1 = 0;
        m_f1Min = m_f1Max = 0.0;
        m_sweepStamp1 = QDateTime();
        if (m_gainChart1) m_gainChart1->setData(QVector<QPointF>());
        if (m_powerChart1) m_powerChart1->setData(QVector<QPointF>());
        changed = true;
    };
    if (m_sweepSel > 0) {
        const QFileInfo fi(dir + QStringLiteral("/sweep_data_%1.txt").arg(m_sweepSel));
        if (!fi.exists()) {
            if (m_sweepN1 != 0 || m_sweepStamp1.isValid()) clearJumpCharts();
        } else if (fi.lastModified() != m_sweepStamp1) {
            m_sweepStamp1 = fi.lastModified();
            const int n = loadSweepFile(fi.filePath(), m_gainChart1, m_powerChart1,
                                        &m_f1Min, &m_f1Max);
            if (n > 0) {
                m_sweepN1 = n;
                changed = true;
            } else {
                // 半截/坏文件：清掉旧曲线，显示占位
                m_sweepN1 = 0;
                m_f1Min = m_f1Max = 0.0;
                m_gainChart1->setData(QVector<QPointF>());
                m_powerChart1->setData(QVector<QPointF>());
                changed = true;
            }
        }
    } else if (m_sweepN1 != 0 || m_sweepStamp1.isValid()) {
        clearJumpCharts();
    }

    // ---- 6) 选择框下方显示最优方案；跳变行标题随所选序列与方案更新 ----
    if (m_sweepBestLabel) {
        if (bestSeq > 0) {
            m_sweepBestLabel->setText(QStringLiteral("最优方案：方案 %1").arg(bestSeq));
            m_sweepBestLabel->setToolTip(schemeDescFor(bestSeq));
        } else {
            m_sweepBestLabel->setText(QStringLiteral("最优方案：—"));
            m_sweepBestLabel->setToolTip(QString());
        }
    }
    if (m_sweepJumpCap) {
        if (m_sweepSel > 0) {
            const QString d = schemeDescFor(m_sweepSel);
            QString cap = QStringLiteral("跳变结果 · 序列 %1").arg(m_sweepSel);
            if (!d.isEmpty()) cap += QStringLiteral("（%1）").arg(d);
            m_sweepJumpCap->setText(cap);
        } else {
            m_sweepJumpCap->setText(QStringLiteral("跳变结果（未生成）"));
        }
    }

    if (!changed) return;

    // 上下两组共用同一频率轴，否则并排看曲线会因尺度不同而误判
    double lo = 1e300, hi = -1e300;
    if (m_f0Max > 0) { lo = std::min(lo, m_f0Min); hi = std::max(hi, m_f0Max); }
    if (m_f1Max > 0) { lo = std::min(lo, m_f1Min); hi = std::max(hi, m_f1Max); }
    if (hi > lo) {
        for (DispersionChartView* c : { m_gainChart, m_powerChart, m_gainChart1, m_powerChart1 })
            if (c) c->setXRange(lo, hi);
    }

    if (m_sweepHint) {
        QString txt = m_sweepN0 > 0
            ? QStringLiteral("均匀管 %1 点").arg(m_sweepN0)
            : QStringLiteral("均匀管暂无");
        if (m_sweepSel > 0) {
            txt += m_sweepN1 > 0
                ? QStringLiteral(" · 序列 %1：%2 点").arg(m_sweepSel).arg(m_sweepN1)
                : QStringLiteral(" · 序列 %1 暂无数据").arg(m_sweepSel);
        }
        const QDateTime latest = m_sweepStamp1 > m_sweepStamp ? m_sweepStamp1 : m_sweepStamp;
        if (latest.isValid())
            txt += QStringLiteral(" · %1 更新").arg(latest.toString("HH:mm:ss"));
        m_sweepHint->setText(txt);
    }
}

void guagua::pollProgress()
{
    const SimProgress& p = simProgress;
    updateProgressDisplay(p);
    updateStructureLabels(p);
    updateCutoffLabels(p);

    // 色散曲线：output.txt 有更新（修改时间变化）才重读
    if (m_vpChart && m_kcChart) {
        QFileInfo fi(outputTxtPath());
        if (fi.exists() && fi.lastModified() != m_outTxtStamp) {
            m_outTxtStamp = fi.lastModified();
            QVector<QPointF> vpPts, kcPts;
            loadDispersion(vpPts, kcPts);
            if (!vpPts.isEmpty()) {
                m_vpChart->setData(vpPts);
                m_kcChart->setData(kcPts);
            }
        }
    }

    // 均匀管扫频曲线：sweep_data_0.txt 有更新时重读（放在提前返回之前）
    refreshSweepCharts();

    // 数值有变化才重绘两个视图
    if (sameProgress(p, m_lastProgress)) return;
    m_lastProgress = p;

    if (m_sectionView)
        m_sectionView->setData(p.Ra, p.Rb, p.width, p.Rc, p.Rg, p.angle);

    if (m_singleView)
        m_singleView->setData(p.L, p.width, p.Ra, p.Rb, p.Rc);

    if (m_sideView) {
        TubeSideData td;
        td.tubeLength = p.tubeLength;
        td.a1 = p.att1_A; td.b1 = p.att1_B; td.c1 = p.att1_C; td.d1 = p.att1_D;
        td.a2 = p.att2_A; td.b2 = p.att2_B; td.c2 = p.att2_C; td.d2 = p.att2_D;
        td.tubeType = (td.b2 > td.b1 && td.c2 > td.b2) ? 3 : 2;
        m_sideView->setData(td);
    }
}

void guagua::updateProgressDisplay(const SimProgress& p)
{
    QStringList lines;
    lines << QString("[Stage %1]").arg(p.stage);

    switch (p.stage) {
    case 0:
        lines << "等待仿真开始...";
        break;
    case 1:
        lines << QString("参数初始化完成，管型: %1 段管子").arg((int)p.tubeType);
        break;
    case 2:
        lines << QString("单周期色散结构已更新");
        break;
    case 3:
        lines << QString("单周期色散结构已更新");
        lines << QString("初次电压优化完成");
        lines << QString("  当前 L: %1 mm").arg(p.L, 0, 'f', 3);
        break;
    case 4:
        lines << QString("单周期色散结构已更新");
        lines << QString("精确电压优化完成");
        lines << QString("  最佳电压: %1 V").arg(p.bestV, 0, 'f', 1);
        break;
    case 5:
        lines << QString("单周期色散结构已更新");
        lines << QString("管长已更新: %1 mm").arg(p.tubeLength, 0, 'f', 1);
        if (p.L_cut1 > 0) {
            lines << QString("截断与衰减已更新");
            lines << QString("  截断一: %1 mm").arg(p.L_cut1, 0, 'f', 1);
        }
        if (p.L_cut2 > 0) {
            lines << QString("  截断二: %1 mm").arg(p.L_cut2, 0, 'f', 1);
        }
        break;
    default:
        lines << QString("单周期色散结构已完成");
        lines << QString("管长: %1 mm  最佳电压: %2 V").arg(p.tubeLength, 0, 'f', 1).arg(p.bestV, 0, 'f', 1);
        if (p.L_cut1 > 0) lines << QString("截断与衰减已完成");
        break;
    }

    if (p.stage >= 2) lines << "";
    if (p.bestV > 0 && p.stage < 4) lines << QString("最佳电压: %1 V").arg(p.bestV, 0, 'f', 1);
    if (p.tubeLength > 0 && p.stage < 5) lines << QString("管长: %1 mm").arg(p.tubeLength, 0, 'f', 1);

    m_progressLabel->setText(lines.join("\n"));
}

void guagua::updateStructureLabels(const SimProgress& p)
{
    // 单周期色散结构页 —— 结构参数
    setVal("Ra",   p.Ra);       // 螺旋线内半径
    setVal("Rb",   p.Rb);       // 螺旋线外半径
    setVal("del",  p.width);    // 螺旋线线宽
    setVal("L",    p.L);        // 螺距
    setVal("Rc",   p.Rc);       // 屏蔽壳（管壳 c）内半径
    setVal("Rg",   p.Rg);       // 翼片内半径（g）
    setVal("angle", p.angle);   // 翼片圆心角

    // 管长·截断·衰减页 —— 基本信息
    setVal("tubeLen", p.tubeLength, 1);
    setVal("bestV",   p.bestV, 1);
    if (m_val.contains("tubeType")) {
        m_val["tubeType"]->setText(p.tubeType > 0
            ? QString::number((int)p.tubeType) : QStringLiteral("—"));
    }

    // 状态栏
    statusBar()->showMessage(QString("Stage: %1  |  最佳电压: %2 V  |  管型: %3  |  管长: %4 mm")
        .arg(p.stage).arg(p.bestV, 0, 'f', 1).arg((int)p.tubeType).arg(p.tubeLength, 0, 'f', 1));
}

void guagua::updateCutoffLabels(const SimProgress& p)
{
    // 截断位置
    setVal("cut1", p.L_cut1, 1);
    setVal("cut2", p.L_cut2, 1);

    // 衰减一 A~D
    setVal("att1A", p.att1_A, 1);
    setVal("att1B", p.att1_B, 1);
    setVal("att1C", p.att1_C, 1);
    setVal("att1D", p.att1_D, 1);

    // 衰减二 A~D（两段管时无此数据，显示 —）
    setVal("att2A", p.att2_A, 1);
    setVal("att2B", p.att2_B, 1);
    setVal("att2C", p.att2_C, 1);
    setVal("att2D", p.att2_D, 1);
}
