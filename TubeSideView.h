#pragma once

#include <QWidget>

// 侧视图数据结构
// 每组衰减参数为距离量（mm）：
//   A–B ：第一段衰减（截断前的管段末端）
//   B–C ：截断区
//   C–D ：第二段衰减（截断后的管段起始段）
struct TubeSideData {
    double tubeLength = 0;
    int    tubeType = 0;                                   // 2=两段管(1处截断) 3=三段管(2处截断)
    double a1 = 0, b1 = 0, c1 = 0, d1 = 0;                 // 第一个截断处
    double a2 = 0, b2 = 0, c2 = 0, d2 = 0;                 // 第二个截断处（三段管）
};

// 管子侧视图：管长 / 截断位置 / 衰减段相对位置
class TubeSideView : public QWidget
{
public:
    explicit TubeSideView(QWidget* parent = nullptr);

    void setData(const TubeSideData& d);

    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    TubeSideData m_d;
    bool m_has = false;
};
