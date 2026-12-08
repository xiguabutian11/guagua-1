#include "CrossSectionView.h"

#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QVector>
#include <QtMath>

namespace {

const QColor kPanel (0x17, 0x1C, 0x25);
const QColor kBorder(0x2A, 0x33, 0x42);
const QColor kHelix (0x00, 0xC8, 0xD7);
const QColor kVane  (0x33, 0x3F, 0x50);
const QColor kVaneEdge(0x5B, 0x6B, 0x80);
const QColor kShield(0x7A, 0x87, 0x99);
const QColor kHint  (0x55, 0x60, 0x73);

// 环形扇形（翼片）：内半径 rIn，外半径 rOut，以 baseDeg 为中心张开 angleDeg
QPolygonF annularSector(const QPointF& c, double rIn, double rOut,
                        double baseDeg, double angleDeg)
{
    const int seg = qMax(10, int(angleDeg / 3.0));
    const double a0 = qDegreesToRadians(baseDeg - angleDeg / 2.0);
    const double a1 = qDegreesToRadians(baseDeg + angleDeg / 2.0);

    QPolygonF poly;
    for (int i = 0; i <= seg; ++i) {
        const double a = a0 + (a1 - a0) * i / seg;
        poly << c + QPointF(rOut * qCos(a), rOut * qSin(a));
    }
    for (int i = seg; i >= 0; --i) {
        const double a = a0 + (a1 - a0) * i / seg;
        poly << c + QPointF(rIn * qCos(a), rIn * qSin(a));
    }
    return poly;
}

} // namespace

CrossSectionView::CrossSectionView(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

QSize CrossSectionView::minimumSizeHint() const
{
    return QSize(300, 300);
}

void CrossSectionView::setData(double Ra, double Rb, double del,
                               double shellR, double vaneR, double fir)
{
    m_Ra  = Ra;
    m_Rb  = Rb;
    m_del = del;
    m_shellR = shellR;
    m_vaneR  = vaneR;
    m_fir = fir;
    m_has = (m_shellR > 0.05 && m_Rb > 0);
    update();
}

void CrossSectionView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF panel = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(kBorder, 1));
    p.setBrush(kPanel);
    p.drawRoundedRect(panel, 10, 10);

    QFont fHint("Microsoft YaHei UI");
    fHint.setPixelSize(10);

    if (!m_has) {
        QFont f("Microsoft YaHei UI");
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(kHint);
        p.drawText(panel, Qt::AlignCenter, QStringLiteral("等待仿真数据…"));
        return;
    }

    // ---------------- 绘图区：正方形，居中 ----------------
    const double pad    = 20.0;
    const double footH  = 20.0;                       // 底部说明行
    const double side   = qMin(panel.width() - pad * 2.0,
                               panel.height() - pad * 2.0 - footH);
    if (side < 60.0) return;

    const QRectF geo(panel.left() + (panel.width() - side) / 2.0,
                     panel.top() + pad, side, side);
    const QPointF c = geo.center();

    const double shellW = qBound(6.0, side * 0.018, 12.0);   // 屏蔽壳壁厚（像素）
    const double maxR   = qMax(m_shellR, qMax(m_Rb, m_Ra));
    const double s      = (side / 2.0 - 10.0 - shellW) / maxR;  // px per mm

    const double rRa = m_Ra * s;
    const double rRb = m_Rb * s;
    const double rRg = m_vaneR * s;
    const double rRc = m_shellR * s;

    // 中心十字虚线（垫底）
    QColor cross = kShield;
    cross.setAlpha(45);
    p.setPen(QPen(cross, 1.0, Qt::DotLine));
    p.drawLine(QPointF(geo.left(), c.y()), QPointF(geo.right(), c.y()));
    p.drawLine(QPointF(c.x(), geo.top()), QPointF(c.x(), geo.bottom()));

    // ---------------- 翼片：3 片环形扇形，Rg(内) ~ Rc(屏蔽壳内壁)，圆心角 fir ----------------
    // 一片正朝上，径向测量线从这片翼片中间穿过（彩点落在翼片上）
    if (m_fir > 0.5 && rRg > 1.0) {
        const double bases[] = { -90.0, 30.0, 150.0 };
        const double span = qMin(m_fir, 120.0);
        const double rIn  = qMin(rRg, rRc - 0.5);
        p.setBrush(kVane);
        p.setPen(QPen(kVaneEdge, 1.0));
        for (double base : bases)
            p.drawPolygon(annularSector(c, rIn, rRc, base, span));
    }

    // ---------------- 夹持杆：3 根 T 型杆，插在翼片空隙中心 ----------------
    // input.txt 的 6 点轮廓可完全按 b/c 等比参数化（复算误差 < 1e-6）：
    //   点1/点2 半径 = b（杆脚贴住螺旋线外圆）
    //   点5/点6 半径 = c（法兰顶住屏蔽壳内壁）
    //   杆脚半宽 = 0.19b、法兰半宽 = 0.44b、台阶位于 b→c 的 60% 处
    // 镜像轴即 P1–P6 那条径向线；杆沿轴贯穿，z 恒为 0，故按直线建模。
    const QColor rodEdge(SectionColor::Rod);
    QColor rodFill(SectionColor::Rod);
    rodFill.setAlpha(62);
    const bool hasRod = (rRb > 1.0 && rRc > rRb * 1.02);
    if (hasRod) {
        const double rBot = rRb;                       // 贴螺旋线
        const double rTop = rRc;                       // 顶屏蔽壳
        const double rMid = rBot + 0.6 * (rTop - rBot);
        const double xA   = 0.19 * rRb;                // 杆脚半宽（像素）
        const double xB   = 0.44 * rRb;                // 法兰半宽（像素）

        const QPointF half[6] = {                      // P1 → P6（半径递增）
            { 0.0, rBot }, { xA, rBot }, { xA, rMid },
            {  xB, rMid }, { xB, rTop }, { 0.0, rTop },
        };

        // 角位：翼片中心 -90 / 30 / 150，其空隙中心 -30 / 90 / 210
        const double bases[] = { -30.0, 90.0, 210.0 };
        p.setBrush(rodFill);
        p.setPen(QPen(rodEdge, 1.2));
        for (double base : bases) {
            const double a  = qDegreesToRadians(base - 90.0);
            const double ca = qCos(a), sa = qSin(a);
            QPolygonF poly;
            for (const QPointF& q : half)              // 右半边
                poly << c + QPointF(q.x() * ca - q.y() * sa,
                                    q.x() * sa + q.y() * ca);
            for (int i = 5; i >= 0; --i) {             // 左半边（镜像）
                const QPointF q = half[i];
                poly << c + QPointF(-q.x() * ca - q.y() * sa,
                                    -q.x() * sa + q.y() * ca);
            }
            p.drawPolygon(poly);
        }
    }

    // ---------------- 屏蔽壳：最外层圆环，Rc 为内壁 ----------------
    {
        QPainterPath ring;
        ring.setFillRule(Qt::OddEvenFill);
        ring.addEllipse(c, rRc + shellW, rRc + shellW);
        ring.addEllipse(c, rRc, rRc);
        QColor fill = kShield;
        fill.setAlpha(110);
        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawPath(ring);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kShield, 1.8));
        p.drawEllipse(c, rRc, rRc);                      // 内壁
        QColor outer = kShield;
        outer.setAlpha(110);
        p.setPen(QPen(outer, 1.0));
        p.drawEllipse(c, rRc + shellW, rRc + shellW);    // 外壁
    }

    // ---------------- 螺旋线：Ra 内圈 + Rb 外圈 ----------------
    if (rRb > rRa + 0.5) {
        QPainterPath band;                                 // 仅两圈之间着色，Ra 内部保持空
        band.setFillRule(Qt::OddEvenFill);
        band.addEllipse(c, rRb, rRb);
        band.addEllipse(c, rRa, rRa);
        QColor fill = kHelix;
        fill.setAlpha(30);
        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawPath(band);
    }
    {
        QColor glow = kHelix;
        glow.setAlpha(45);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(glow, 5.0));
        p.drawEllipse(c, rRa, rRa);
        p.drawEllipse(c, rRb, rRb);

        p.setPen(QPen(kHelix, 2.2));
        p.drawEllipse(c, rRa, rRa);
        p.drawEllipse(c, rRb, rRb);
    }

    // ---------------- 圆心实心点 ----------------
    {
        p.setPen(Qt::NoPen);
        QColor dot = kShield.lighter(125);
        p.setBrush(dot);
        p.drawEllipse(c, 3.2, 3.2);
    }

    // ---------------- 径向测量线：实线，圆心 → 外壳，正上方 ----------------
    {
        QColor axis = kShield;
        axis.setAlpha(165);
        p.setPen(QPen(axis, 1.2));
        p.drawLine(QPointF(c.x(), c.y()), QPointF(c.x(), c.y() - (rRc + shellW)));

        QFont fTag("Microsoft YaHei UI");
        fTag.setPixelSize(15);
        fTag.setBold(true);
        p.setFont(fTag);

        struct Tag { double r; QColor col; QString txt; };
        const QVector<Tag> tags = {                          // 红 / 蓝 / 黄 / 绿
            { rRc, QColor(SectionColor::Rc), QStringLiteral("Rc") },   // 黄 屏蔽壳内半径
            { rRg, QColor(SectionColor::Rg), QStringLiteral("Rg") },   // 绿 翼片内半径
            { rRb, QColor(SectionColor::Rb), QStringLiteral("Rb") },   // 蓝 螺旋线外半径
            { rRa, QColor(SectionColor::Ra), QStringLiteral("Ra") },   // 红 螺旋线内半径
        };

        QVector<QRectF> used;
        for (const Tag& t : tags) {
            if (t.r < 5.0) continue;
            const QPointF pt(c.x(), c.y() - t.r);

            // 圆环上的实心点（带深色描边，压在圆环线上也清晰）
            p.setBrush(t.col);
            p.setPen(QPen(QColor(0x14, 0x18, 0x1F), 1.5));
            p.drawEllipse(pt, 4.2, 4.2);

            // 标签严格沿垂直方向排列：右 / 左 / 右上 / 左上
            const double bw = 34.0, bh = 20.0;
            const QPointF offs[4] = {
                {  12.0, -bh / 2.0 }, { -bw - 12.0, -bh / 2.0 },
                {  12.0, -bh - 3.0 }, { -bw - 12.0, -bh - 3.0 },
            };
            QRectF box;
            bool ok = false;
            for (const QPointF& o : offs) {
                QRectF cand(pt.x() + o.x(), pt.y() + o.y(), bw, bh);
                if (cand.right() > panel.right() - 6.0 ||
                    cand.left()  < panel.left()  + 6.0) continue;
                bool clash = false;
                for (const QRectF& u : used)
                    if (u.adjusted(-3, -3, 3, 3).intersects(cand)) { clash = true; break; }
                if (!clash) { box = cand; ok = true; break; }
            }
            if (!ok) continue;
            used << box;
            p.setPen(QColor(0x0A, 0x0D, 0x13));                 // 深色底衬，压在翼片上仍清晰
            p.drawText(box.adjusted(1, 1, 1, 1),
                       Qt::AlignLeft | Qt::AlignVCenter, t.txt);
            p.setPen(t.col);
            p.drawText(box, Qt::AlignLeft | Qt::AlignVCenter, t.txt);
        }
    }

    // ---------------- 图例：夹持杆 ----------------
    if (hasRod) {
        const QRectF chip(geo.left() + 3.0, geo.top() + 3.0, 10.0, 10.0);
        p.setPen(QPen(rodEdge, 1.0));
        p.setBrush(rodFill);
        p.drawRoundedRect(chip, 2, 2);
        p.setFont(fHint);
        p.setPen(rodEdge);
        p.drawText(QPointF(chip.right() + 5.0, chip.bottom() - 0.5),
                   QStringLiteral("夹持杆 ×3"));
    }

    // ---------------- 底部说明 ----------------
    p.setFont(fHint);
    p.setPen(kHint);
    p.drawText(QRectF(panel.left(), geo.bottom() + 4.0, panel.width(), footH),
               Qt::AlignCenter, QStringLiteral("截面按真实比例缩放 · 翼片外缘贴合屏蔽壳内壁"));
}
