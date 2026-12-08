#pragma once

#include <QWidget>

// 截面图与参数卡共用的符号配色（红/蓝/黄/绿）
namespace SectionColor {
constexpr const char* Ra = "#FF5A5A";   // 螺旋线内半径
constexpr const char* Rb = "#4C9AFF";   // 螺旋线外半径
constexpr const char* Rc = "#FFC53D";   // 屏蔽壳内半径
constexpr const char* Rg = "#3DD68C";   // 翼片内半径
constexpr const char* Rod = "#A78BFA";  // T 型夹持杆
}

// 单周期色散结构截面视图
// 用 QPainter 绘制（符号与 TAUAUTO 的 input 映射一致）：
//   Ra 螺旋线内半径 / Rb 螺旋线外半径 —— 两根同心圆，两圈之间为螺旋线截面带
//   Rc 管壳（屏蔽壳）内半径 —— 最外层圆环的内壁
//   Rg 翼片内半径 —— 3 片环形扇形的内缘（可悬空），外缘贴住屏蔽壳内壁
//   fir 翼片圆心角
//   夹持杆 —— 3 根 T 型杆（input.txt 的 6 点轮廓镜像而成），插在翼片空隙中心，
//             杆脚贴螺旋线外圆，法兰顶屏蔽壳内壁
class CrossSectionView : public QWidget
{
public:
    explicit CrossSectionView(QWidget* parent = nullptr);

    // 单位统一为 mm（fir 为度）
    // 参数顺序对应 SimProgress：Ra, Rb, del, Rc(壳), Rg(翼片内径), fir
    void setData(double Ra, double Rb, double del, double shellR, double vaneR, double fir);

    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    double m_Ra  = 0;   // 螺旋线内半径
    double m_Rb  = 0;   // 螺旋线外半径
    double m_del = 0;   // 螺旋线线宽
    double m_shellR = 0; // 屏蔽壳内半径 (Rc)
    double m_vaneR  = 0; // 翼片内半径   (Rg)
    double m_fir = 0;    // 翼片圆心角
    bool   m_has = false;
};
