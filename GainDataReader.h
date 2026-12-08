#pragma once

// gain_data.txt 读取器
// ---------------------------------------------------------------------------
// TAUAUTO 在三个终态出口调用 writeDataToFile("gain_data.txt", ...)，
// 文件里已包含：设计参数 / 色散结构参数 / 管长与衰减 / 逐频点增益与输出功率。
// 本读取器只做解析，不依赖 TAUAUTO 的任何头文件（TAUAUTO 侧零改动）。
// ---------------------------------------------------------------------------

#include <QString>
#include <QStringList>
#include <QVector>

struct SweepRow
{
    double fre  = 0;   // GHz
    double gain = 0;   // dB
    double pout = 0;   // W
};

struct GainRecord
{
    // ---- 设计参数段 ----
    double goalV    = 0;   // 工作电压 V
    double goalFmin = 0;   // 工作频段下限 GHz
    double goalFmax = 0;   // 工作频段上限 GHz
    double goalGain = 0;   // 目标增益 dB
    double goalPout = 0;   // 目标输出功率 W

    // ---- 色散结构参数段（mm） ----
    double ra    = 0;   // 螺旋线内半径
    double rb    = 0;   // 螺旋线外半径
    double pitch = 0;   // 螺距
    double rc    = 0;   // 管壳内径
    double rg    = 0;   // 翼片内半径
    double del   = 0;   // 螺旋线宽度
    double fir   = 0;   // 翼片角度

    // ---- 管长 · 截断 · 衰减段（mm） ----
    double tubeLen = 0;
    double a1 = 0, b1 = 0, c1 = 0, d1 = 0;   // 一 / 二段衰减（截断一）
    double a2 = 0, b2 = 0, c2 = 0, d2 = 0;   // 三 / 四段衰减（截断二）
    double cut1 = 0, cut2 = 0;   // 第一处截断区间：起点 / 终点
    double cut3 = 0, cut4 = 0;   // 第二处截断区间：起点 / 终点（多跳变时才有）

    // ---- 扫频表 ----
    QVector<SweepRow> sweep;

    // ---- 统计量（从扫频表算，poutMin 即「最小输出功率」） ----
    double poutMin = 0, poutMax = 0, poutMean = 0;
    double gainMin = 0, gainMax = 0, gainMean = 0;

    QStringList warnings;      // 缺字段等问题，不中断解析

    bool valid() const { return pitch > 0 && sweep.size() >= 2; }
};

struct GainParseResult
{
    bool        ok = false;
    GainRecord  record;
    QString     error;
};

// 解析 gain_data.txt（自动识别 UTF-8 / 系统 ANSI 编码）
GainParseResult readGainData(const QString& path);

// 文件内容 sha256（用于去重入库）
QString fileSha256(const QString& path);
