#include "SinglePeriodView.h"

#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>
#include <QPolygonF>
#include <QVector>
#include <QtMath>

namespace {

const QColor kPanel (0x17, 0x1C, 0x25);
const QColor kBorder(0x2A, 0x33, 0x42);
const QColor kHelix (0x00, 0xC8, 0xD7);
const QColor kShell (0x3E, 0x4B, 0x5E);
const QColor kTag   (0x8A, 0x94, 0xA6);
const QColor kHint  (0x55, 0x60, 0x73);
const QColor kDim   (0x96, 0xA2, 0xB4);

void drawArrowHead(QPainter& p, const QPointF& tip, const QPointF& dir)
{
    QPolygonF tri;
    const QPointF n(-dir.y(), dir.x());
    tri << tip
        << tip + dir * 6.0 + n * 3.2
        << tip + dir * 6.0 - n * 3.2;
    p.setPen(Qt::NoPen);
    p.setBrush(kDim);
    p.drawPolygon(tri);
}

} // namespace

SinglePeriodView::SinglePeriodView(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(212);
}

QSize SinglePeriodView::minimumSizeHint() const
{
    return QSize(420, 212);
}

QSize SinglePeriodView::sizeHint() const
{
    return QSize(640, 212);
}

void SinglePeriodView::setData(double pitch, double del, double ra, double rb, double rc)
{
    m_pitch = pitch;
    m_del   = del;
    m_ra    = ra;
    m_rb    = rb;
    m_rc    = rc;
    m_has   = (m_pitch > 1e-6 && m_rb > 1e-6);
    update();
}

void SinglePeriodView::paintEvent(QPaintEvent*)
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
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(kHint);
        p.drawText(panel, Qt::AlignCenter, QStringLiteral("等待仿真数据…"));
        return;
    }

    // ---------------- 标题 ----------------
    QFont fCap("Microsoft YaHei UI");
    fCap.setPixelSize(11);
    p.setFont(fCap);
    p.setPen(kTag);
    QRectF titleBar(panel.left() + 16.0, panel.top() + 7.0, panel.width() - 32.0, 16.0);
    p.drawText(titleBar, Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("螺旋线侧视 · 按真实比例"));
    p.setFont(fHint);
    p.setPen(kHint);
    p.drawText(titleBar, Qt::AlignRight | Qt::AlignVCenter,
               QStringLiteral("一节螺距 L 标于下方"));

    // ---------------- 绘图区 ----------------
    const QRectF plot(panel.left() + 30.0, panel.top() + 30.0,
                      panel.width() - 60.0, panel.height() - 30.0 - 46.0);
    if (plot.width() < 90.0 || plot.height() < 40.0) return;

    const double L    = m_pitch;
    const double rOut = m_rb;
    const double rIn  = qBound(0.0, m_ra, m_rb * 0.985);
    const double wmm  = qBound(0.02 * L, m_del, 0.80 * L);   // 轴向带宽

    const double turns = 3.0;                     // 三个周期，能看出缠绕方向
    const double spanX = turns * L + wmm;
    const double s = qMin((plot.width()  - 12.0) / spanX,
                          (plot.height() - 6.0)  / (2.0 * rOut * 1.42));  // 上方留标注空间
    if (s <= 0.0) return;

    const double wpx = wmm * s;
    const double x0  = plot.center().x() - spanX * s / 2.0;
    const double yc  = plot.center().y();

    auto Xof = [&](double t) { return x0 + (L * t / (2.0 * M_PI)) * s; };
    auto Yo  = [&](double t) { return yc - rOut * qSin(t) * s; };   // 外沿
    auto Yi  = [&](double t) { return yc - rIn  * qSin(t) * s; };   // 内沿

    p.save();
    p.setClipRect(plot.adjusted(-2, -2, 2, 2));

    // 管轴中心线
    QColor axis = kShell;
    axis.setAlpha(130);
    p.setPen(QPen(axis, 1.0, Qt::DotLine));
    p.drawLine(QPointF(plot.left(), yc), QPointF(plot.right(), yc));

    // ---------------- 螺旋带：按 cosθ 分 8 档明暗，暗档先画（背面），亮档后画（正面） ----------------
    const int    BANDS = 8;
    const int    N     = 480;                     // 3 圈 × 160 段
    const double th0   = 0.0;
    const double th1   = turns * 2.0 * M_PI;
    const double dth   = (th1 - th0) / N;

    QVector<QPainterPath> paths(BANDS);
    for (int i = 0; i < BANDS; ++i) paths[i].setFillRule(Qt::WindingFill);

    for (int i = 0; i < N; ++i) {
        const double t1 = th0 + i * dth;
        const double t2 = t1 + dth;
        const double tm = (t1 + t2) * 0.5;
        const double c  = (qCos(tm) + 1.0) * 0.5;          // 0 = 背面, 1 = 正面
        const int    k  = qBound(0, int(c * BANDS), BANDS - 1);

        const double x1 = Xof(t1), x2 = Xof(t2);
        const double yo1 = Yo(t1), yo2 = Yo(t2);
        const double yi1 = Yi(t1), yi2 = Yi(t2);

        QPolygonF q;
        q << QPointF(x1,        yo1)     // 前沿·外
          << QPointF(x2,        yo2)
          << QPointF(x2 + wpx,  yo2)     // 后沿·外
          << QPointF(x1 + wpx,  yo1)
          << QPointF(x1 + wpx,  yi1)     // 后沿·内
          << QPointF(x2 + wpx,  yi2)
          << QPointF(x2,        yi2)     // 前沿·内
          << QPointF(x1,        yi1);
        paths[k].addPolygon(q);
    }

    p.setPen(Qt::NoPen);
    for (int k = 0; k < BANDS; ++k) {
        const double u = double(k) / double(BANDS - 1);
        QColor col = QColor::fromHslF(187.0 / 360.0,
                                     0.55 + 0.45 * u,          // 背面偏灰，正面饱和
                                     0.20 + 0.26 * u);         // 背面暗，正面亮
        p.setBrush(col);
        p.drawPath(paths[k]);
    }

    p.restore();

    // ---------------- 螺距 L 尺寸线（中间那一圈） ----------------
    const double xA = Xof(2.0 * M_PI);
    const double xB = Xof(4.0 * M_PI);
    const double yL = panel.bottom() - 30.0;

    QColor guide = kHint;
    guide.setAlpha(85);
    p.setPen(QPen(guide, 1.0, Qt::DashLine));
    p.drawLine(QPointF(xA, plot.top() + 2.0), QPointF(xA, yL - 5.0));
    p.drawLine(QPointF(xB, plot.top() + 2.0), QPointF(xB, yL - 5.0));

    p.setPen(QPen(kDim, 1.0));
    p.drawLine(QPointF(xA, yL - 5.0), QPointF(xA, yL + 5.0));
    p.drawLine(QPointF(xB, yL - 5.0), QPointF(xB, yL + 5.0));
    p.drawLine(QPointF(xA, yL), QPointF(xB, yL));
    drawArrowHead(p, QPointF(xA, yL), QPointF(-1, 0));
    drawArrowHead(p, QPointF(xB, yL), QPointF(1, 0));

    p.setFont(fHint);
    p.setPen(kTag);
    p.drawText(QRectF(xA - 90.0, yL + 5.0, (xB - xA) + 180.0, 15.0), Qt::AlignCenter,
               QStringLiteral("L = %1 mm（螺距）").arg(m_pitch, 0, 'f', 3));

    // ---------------- 带宽 del（水平尺寸，标在中间一圈的正上方） ----------------
    const double tp   = 2.5 * M_PI;          // 中间周期的峰值
    const double xp   = Xof(tp);
    const double yTop = Yo(tp);
    const double yA   = qMax(yTop - 13.0, panel.top() + 24.0);

    p.setPen(QPen(kDim, 1.0));
    p.drawLine(QPointF(xp,        yTop - 2.0), QPointF(xp,        yA));
    p.drawLine(QPointF(xp + wpx,  yTop - 2.0), QPointF(xp + wpx,  yA));

    if (wpx >= 10.0) {
        p.drawLine(QPointF(xp, yA), QPointF(xp + wpx, yA));
        drawArrowHead(p, QPointF(xp,       yA), QPointF(-1, 0));
        drawArrowHead(p, QPointF(xp + wpx, yA), QPointF( 1, 0));
    }

    const QString delText = QStringLiteral("del = %1 mm（带宽）").arg(m_del, 0, 'f', 3);
    const double tw = QFontMetricsF(fHint).horizontalAdvance(delText) + 4.0;
    double tx = xp + wpx + 10.0;
    if (tx + tw > panel.right() - 12.0)
        tx = xp - 10.0 - tw;
    p.setPen(kTag);
    p.drawText(QRectF(tx, yA - 8.0, tw, 16.0), Qt::AlignLeft | Qt::AlignVCenter, delText);
}
