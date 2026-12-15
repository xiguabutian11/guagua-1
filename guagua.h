#pragma once

#include <QtWidgets/QMainWindow>
#include "ui_guagua.h"
#include <QThread>
#include <QTimer>
#include <QLabel>
#include <QListWidget>
#include <QStackedWidget>
#include <QComboBox>
#include <QHash>
#include "CrossSectionView.h"
#include "SinglePeriodView.h"
#include "TubeSideView.h"
#include "DispersionChartView.h"
#include "SimDatabase.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>
#include <QPushButton>
#include <QLineEdit>
#include <QVector>
#include <string>
#include <vector>

class HistoryPage;

// ===== Structs mirrored from TAUAUTO (defined here so MOC stays happy) =====
struct SimulationParams {
    double minfre = 8, maxfre = 10, V = 10000, Pout = 500, Gain = 30;
    double sweep_point = 10, Vcha = 200, V_change = 1000, Vjiange = 5;
    double com_fmin = 1, hf = 0.5;
    // 留空 = 由 TAUAUTO 的 detectProjectRoot() 在运行时定位（两端结构体布局必须一致）
    std::string TAUAUTO_PATH;
    std::string Projectpath;
    // 跳变策略（原为仿真中途的弹窗询问，改由界面选择）
    //   0 = 不执行跳变优化，1 = 执行单跳变优化（多跳变待实现）
    int jumpMode = 0;
    // 跳变方案（「跳变设置」页）：每个元素 = 一组跳变点位置；
    // 图片序列号由 TAUAUTO 按顺序自动生成 1,2,3...
    std::vector<std::vector<int>> jumpTasks;
};

struct SimProgress {
    double Ra = 0, Rb = 0, L = 0, Rc = 0, Rg = 0;
    double width = 0, angle = 0;
    double bestV = 0, tubeLength = 0, tubeType = 1;
    double L_cut1 = 0, L_cut2 = 0;
    double att1_A = 0, att1_B = 0, att1_C = 0, att1_D = 0;
    double att2_A = 0, att2_B = 0, att2_C = 0, att2_D = 0;
    int    stage = 0;
    bool   running = false;
};

// Simulation worker thread
class SimulationThread : public QThread {
    Q_OBJECT
public:
    explicit SimulationThread(QObject* parent = nullptr) : QThread(parent) {}
    void setParams(const SimulationParams& p) { m_params = p; }
protected:
    void run() override;
signals:
    void finished(int result);
private:
    SimulationParams m_params;
};

class guagua : public QMainWindow
{
    Q_OBJECT

public:
    guagua(QWidget *parent = nullptr);
    ~guagua();

private slots:
    void onStartClicked();
    void onSimulationFinished(int result);
    void pollProgress();
    void checkGainData();       // 轮询 gain_data.txt，有更新则快照并入库

private:
    void updateProgressDisplay(const SimProgress& p);
    void updateStructureLabels(const SimProgress& p);
    void updateCutoffLabels(const SimProgress& p);
    void refreshSweepCharts();                  // 读 sweep_data_0 与所选跳变序列刷新扫频曲线
    // 读单个 sweep_data 文件；成功返回频点数，失败返回 -1（不改动视图）
    // fLo/fHi 回传该文件覆盖的频率范围（GHz），用于多图共用横轴
    int  loadSweepFile(const QString& path, DispersionChartView* gainChart,
                       DispersionChartView* powerChart,
                       double* fLo = nullptr, double* fHi = nullptr);
    void setVal(const QString& key, double v, int prec = 3);
    // ---- 跳变设置页（页 2）：方案行增删与编号 ----
    void addJumpSchemeRow();
    void removeJumpSchemeRow(QWidget* box);
    void renumberJumpRows();

    // 跳变方案行（顺序即图片序列号 - 1）
    struct JumpSchemeRow {
        QWidget*   box = nullptr;
        QLabel*    nameLabel = nullptr;
        QLabel*    seqLabel = nullptr;
        QLineEdit* edit = nullptr;
    };

    Ui::guaguaClass ui;
    SimulationThread* m_worker = nullptr;
    QTimer* m_pollTimer = nullptr;
    QLabel* m_progressLabel = nullptr;
    QListWidget* m_navList = nullptr;       // 左侧导航
    QStackedWidget* m_navStack = nullptr;   // 主内容区页面栈
    QComboBox* m_jumpCombo = nullptr;       // 跳变策略（当前：不跳变 / 单跳变，后续可扩展）
    QHash<QString, QLabel*> m_val;          // 数据页数值标签（key -> label）
    CrossSectionView* m_sectionView = nullptr;  // 截面视图
    SinglePeriodView* m_singleView = nullptr;   // 单周期侧视图（螺距/线宽）
    TubeSideView* m_sideView = nullptr;         // 侧视图
    DispersionChartView* m_vpChart = nullptr;   // 频率-相速曲线
    DispersionChartView* m_kcChart = nullptr;   // 频率-阻抗曲线
    DispersionChartView* m_gainChart = nullptr;  // 扫频-增益曲线（均匀管）
    DispersionChartView* m_powerChart = nullptr; // 扫频-输出功率曲线（均匀管）
    DispersionChartView* m_gainChart1 = nullptr; // 扫频-增益曲线（单跳变）
    DispersionChartView* m_powerChart1 = nullptr;// 扫频-输出功率曲线（单跳变）
    QLabel* m_sweepHint = nullptr;               // 扫频数据状态（点数 / 更新时间）
    QDateTime m_sweepStamp;                      // sweep_data_0.txt 上次读入时间
    QDateTime m_sweepStamp1;                     // 当前所选跳变序列文件的上次读入时间
    int m_sweepN0 = 0;                           // sweep_data_0 频点数（0 = 无数据）
    int m_sweepN1 = 0;                           // 当前所选跳变序列频点数（0 = 无数据）
    double m_f0Min = 0.0, m_f0Max = 0.0;         // 均匀管频率范围（0 = 未知）
    double m_f1Min = 0.0, m_f1Max = 0.0;         // 当前所选跳变序列频率范围（0 = 未知）
    QComboBox* m_sweepCombo = nullptr;           // 扫频页：跳变序列选择框（对应跳变方案）
    QLabel*    m_sweepJumpCap = nullptr;         // 扫频页：跳变行标题（随所选序列更新）
    QLabel*    m_sweepBestLabel = nullptr;       // 扫频页：选择框下方「最优方案：方案 N」
    int        m_sweepSel = 0;                   // 当前所选跳变序列号（0 = 无跳变数据）
    QString    m_sweepComboSig;                  // 选择框选项签名（变化才重建）
    QDateTime m_outTxtStamp;                    // output.txt 上次加载时的修改时间
    SimProgress m_lastProgress;                 // 上一次刷新时的进度快照（变化才重绘）
    QList<JumpSchemeRow> m_jumpRows;            // 跳变设置页的方案行
    QWidget*    m_jumpHost = nullptr;           // 方案列表容器
    QVBoxLayout* m_jumpLayout = nullptr;        // 方案列表布局
    QLabel*     m_jumpCountLabel = nullptr;     // 「已配置 N 个方案」
    QLabel*     m_jumpEmptyHint = nullptr;      // 空列表提示

    // ---- 结果库（SQLite） ----
    SimDatabase* m_db = nullptr;                // 库句柄（程序目录 guagua.db）
    HistoryPage* m_history = nullptr;           // 历史记录页
    QTimer*      m_dbTimer = nullptr;           // gain_data.txt 轮询
    QDateTime    m_gainStamp;                   // 上次入库时的修改时间
    qint64       m_gainSize = -1;               // 上次入库时的文件大小
};
