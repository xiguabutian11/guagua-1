#pragma once

#include <QWidget>
#include <QVector>
#include <QColor>
#include <QString>
#include <QPointF>

// 单条色散曲线图（QPainter 自绘，深色主题）
// x 轴：频率 f (GHz)，y 轴：相速 vp 或 耦合阻抗 kc
class DispersionChartView : public QWidget
{
public:
    DispersionChartView(const QString& title, const QString& yAxisLabel,
                        const QColor& lineColor, QWidget* parent = nullptr);

    // pts: x = 频率 (GHz)，y = 曲线值；空数组显示占位提示
    void setData(const QVector<QPointF>& pts);

    // 工作频带 [fmin, fmax]（GHz）：带内曲线高亮、两端标出坐标；传 0 或反向表示不启用
    void setFreqRange(double fmin, double fmax);

    // 无数据时的占位文字（默认「暂无数据 / 运行仿真后自动加载」）
    void setEmptyText(const QString& t) { m_emptyText = t; }

    // 固定横轴范围（GHz）：多张图对照时用同一频率尺度；传 0 或反向表示自动
    void setXRange(double xmin, double xmax)
    {
        m_hasX = (xmax > xmin);
        if (m_hasX) { m_xMin = xmin; m_xMax = xmax; }
    }

protected:
    void paintEvent(QPaintEvent* event) override;
    QSize minimumSizeHint() const override { return QSize(300, 240); }

private:
    QString m_title;
    QString m_yLabel;
    QColor  m_line;
    QVector<QPointF> m_pts;   // x=f, y=vp/kc
    double m_fmin = 0.0;      // 工作频带下限（GHz）
    double m_fmax = 0.0;      // 工作频带上限（GHz）
    bool   m_hasRange = false;
    QString m_emptyText;      // 无数据占位文字（空 = 用默认文案）
    bool   m_hasX = false;    // 是否固定横轴范围
    double m_xMin = 0.0;
    double m_xMax = 0.0;
};
