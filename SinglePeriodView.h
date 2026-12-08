#pragma once

#include <QWidget>

// 螺旋线侧视图（单周期为主，前后各带半圈作上下文）
//   横轴 = 轴向（mm），纵轴 = 径向（mm），按真实比例
//   螺旋带绕在 Ra~Rb 上、带宽 del（轴向），投影成斜向缠绕的带子
//   cos(θ) > 0 为朝向观察者一侧（亮），< 0 为背面（暗），形成遮挡关系
//   标注：螺距 L（一个周期的轴向长度）、带宽 del
class SinglePeriodView : public QWidget
{
public:
    explicit SinglePeriodView(QWidget* parent = nullptr);

    // 单位 mm
    void setData(double pitch, double del, double ra, double rb, double rc);

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    double m_pitch = 0;   // 螺距 L
    double m_del   = 0;   // 螺旋线带宽 del
    double m_ra    = 0;   // 螺旋线内半径
    double m_rb    = 0;   // 螺旋线外半径
    double m_rc    = 0;   // 屏蔽壳内半径
    bool   m_has   = false;
};
