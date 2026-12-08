#include "TubeSideView.h"

#include <QPainter>
#include <QPolygonF>
#include <QVector>
#include <QtMath>

namespace {

const QColor kPanel (0x17, 0x1C, 0x25);
const QColor kBorder(0x2A, 0x33, 0x42);
const QColor kHelix (0x00, 0xC8, 0xD7);
const QColor kCaseBg(0x10, 0x15, 0x1C);
const QColor kCaseLn(0x2E, 0x39, 0x49);
const QColor kAtten (0xEF, 0x9F, 0x27);
const QColor kSever (0xE6, 0xEB, 0xF2);
const QColor kTag   (0x8A, 0x94, 0xA6);
const QColor kValue (0xE6, 0xEB, 0xF2);
const QColor kHint  (0x55, 0x60, 0x73);

} // namespace

TubeSideView::TubeSideView(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(230);
}

QSize TubeSideView::minimumSizeHint() const
{
    return QSize(560, 230);
}

void TubeSideView::setData(const TubeSideData& d)
{
    m_d = d;
    m_has = (m_d.tubeLength > 0);
    update();
}

void TubeSideView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF panel = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(kBorder, 1));
    p.setBrush(kPanel);
    p.drawRoundedRect(panel, 10, 10);

    QFont fHint("Microsoft YaHei UI");
    fHint.setPixelSize(11);

    if (!m_has) {
        p.setFont(fHint);
        p.setPen(kHint);
        p.drawText(panel, Qt::AlignCenter, QStringLiteral("等待仿真数据…"));
        return;
    }

    const double L = m_d.tubeLength;

    // ---------------- 画布与坐标映射 ----------------
    const double padL = 38.0, padR = 38.0, padT = 54.0, padB = 54.0;
    QRectF area = panel.adjusted(padL, padT, -padR, -padB);
    if (area.width() < 80.0) return;

    const double tubeH = qMin(58.0, qMax(30.0, area.height() * 0.62));
    const double yMid  = area.top() + tubeH / 2.0;
    const double yTop  = yMid - tubeH / 2.0;
    const double yBot  = yMid + tubeH / 2.0;
    const QRectF tube(area.left(), yTop, area.width(), tubeH);
    const QRectF inner = tube.adjusted(0, 3.0, 0, -3.0);

    auto X = [&](double mm) {
        if (mm < 0) mm = 0;
        if (mm > L) mm = L;
        return area.left() + mm / L * area.width();
    };

    // ---------------- 外壳 ----------------
    p.setPen(QPen(kCaseLn, 1));
    p.setBrush(kCaseBg);
    p.drawRoundedRect(tube, 7, 7);

    // ---------------- 衰减段（A–B / C–D） ----------------
    auto drawBand = [&](double mA, double mB) {
        if (mB <= mA || mB <= 0) return;
        QRectF band(X(mA), yTop + 1.0, X(mB) - X(mA), tubeH - 2.0);
        if (band.width() < 1.0) return;
        QColor c = kAtten;
        c.setAlpha(64);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRect(band);
        // 边界细线
        QColor e = kAtten;
        e.setAlpha(150);
        p.setPen(QPen(e, 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(band.left(), band.top()), QPointF(band.left(), band.bottom()));
        p.drawLine(QPointF(band.right(), band.top()), QPointF(band.right(), band.bottom()));
    };

    const bool threeStage = (m_d.b2 > m_d.b1 && m_d.c2 > m_d.b2);
    drawBand(m_d.a1, m_d.b1);
    drawBand(m_d.c1, m_d.d1);
    if (threeStage) {
        drawBand(m_d.a2, m_d.b2);
        drawBand(m_d.c2, m_d.d2);
    }

    // ---------------- 螺旋线（截断区断开） ----------------
    QVector<QPair<double, double>> segs;   // mm 区间
    bool hasSever1 = (m_d.b1 > 0 && m_d.c1 > m_d.b1);
    bool hasSever2 = threeStage;
    if (!hasSever1) {
        segs << qMakePair(0.0, L);
    } else if (!hasSever2) {
        segs << qMakePair(0.0, m_d.b1) << qMakePair(m_d.c1, L);
    } else {
        segs << qMakePair(0.0, m_d.b1)
             << qMakePair(m_d.c1, m_d.b2)
             << qMakePair(m_d.c2, L);
    }

    p.save();
    p.setClipRect(inner);
    p.setPen(QPen(kHelix, 1.7));
    p.setBrush(Qt::NoBrush);
    for (const auto& seg : segs) {
        const double xa = X(seg.first);
        const double xb = X(seg.second);
        if (xb - xa < 4.0) continue;
        const double amp = tubeH * 0.26;
        const double period = 13.0;
        QPolygonF poly;
        poly << QPointF(xa, yMid);
        bool up = true;
        for (double x = xa + period / 2.0; x < xb - 1.0; x += period / 2.0) {
            poly << QPointF(x, up ? yMid - amp : yMid + amp);
            up = !up;
        }
        poly << QPointF(xb, yMid);
        p.drawPolyline(poly);
    }
    p.restore();

    // ---------------- 截断位置 ----------------
    QFont fSev("Microsoft YaHei UI");
    fSev.setPixelSize(11);

    auto drawSever = [&](double pos, const QString& title, int index) {
        const double x = X(pos);
        QColor c = kSever;
        c.setAlpha(190);
        p.setPen(QPen(c, 1.2, Qt::DashLine));
        p.drawLine(QPointF(x, yTop - 7.0), QPointF(x, yBot + 7.0));

        p.setFont(fSev);
        p.setPen(kValue);
        QString label = QStringLiteral("%1  %2 mm")
                            .arg(title)
                            .arg(pos, 0, 'f', 1);
        QRectF box(x - 72.0, yTop - 26.0, 144.0, 16.0);
        p.drawText(box, Qt::AlignCenter, label);
        Q_UNUSED(index);
    };

    if (hasSever1) {
        drawSever((m_d.b1 + m_d.c1) / 2.0, QStringLiteral("截断一"), 1);
    }
    if (hasSever2) {
        drawSever((m_d.b2 + m_d.c2) / 2.0, QStringLiteral("截断二"), 2);
    }

    // ---------------- A/B/C/D 边界标注 ----------------
    QFont fTag("Microsoft YaHei UI");
    fTag.setPixelSize(10);
    p.setFont(fTag);
    p.setPen(kTag);

    auto tag = [&](double mm, const QString& t) {
        if (mm <= 0 || mm >= L) return;
        p.drawText(QRectF(X(mm) - 12.0, yBot + 9.0, 24.0, 14.0),
                   Qt::AlignCenter, t);
    };

    if (hasSever1) {
        tag(m_d.a1, QStringLiteral("A"));
        tag(m_d.b1, QStringLiteral("B"));
        tag(m_d.c1, QStringLiteral("C"));
        tag(m_d.d1, QStringLiteral("D"));
    }
    if (hasSever2) {
        tag(m_d.a2, QStringLiteral("A₂"));
        tag(m_d.b2, QStringLiteral("B₂"));
        tag(m_d.c2, QStringLiteral("C₂"));
        tag(m_d.d2, QStringLiteral("D₂"));
    }

    // ---------------- 管长尺寸线 ----------------
    const double yDim = panel.bottom() - 26.0;
    QColor dim(0x88, 0x87, 0x80);
    p.setPen(QPen(dim, 1.0));
    p.drawLine(QPointF(area.left(), yDim - 5.0), QPointF(area.left(), yDim + 5.0));
    p.drawLine(QPointF(area.right(), yDim - 5.0), QPointF(area.right(), yDim + 5.0));
    p.drawLine(QPointF(area.left(), yDim), QPointF(area.right(), yDim));

    auto arrow = [&](double x, double dir) {
        QPolygonF tri;
        tri << QPointF(x, yDim)
            << QPointF(x + 6.0 * dir, yDim - 3.5)
            << QPointF(x + 6.0 * dir, yDim + 3.5);
        p.setPen(Qt::NoPen);
        p.setBrush(dim);
        p.drawPolygon(tri);
    };
    arrow(area.left(), 1.0);
    arrow(area.right(), -1.0);

    QFont fDim("Microsoft YaHei UI");
    fDim.setPixelSize(11);
    p.setFont(fDim);
    p.setPen(kTag);
    p.drawText(QRectF(area.left(), yDim + 6.0, area.width(), 16.0),
               Qt::AlignCenter,
               QStringLiteral("管长  %1 mm").arg(L, 0, 'f', 1));

    // ---------------- 图例 ----------------
    QColor bandSwatch = kAtten;
    bandSwatch.setAlpha(120);
    p.setPen(Qt::NoPen);
    p.setBrush(bandSwatch);
    p.drawRect(QRectF(panel.left() + 18.0, panel.top() + 14.0, 14.0, 10.0));

    p.setFont(fHint);
    p.setPen(kTag);
    p.drawText(QRectF(panel.left() + 38.0, panel.top() + 10.0, 150.0, 18.0),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("衰减段"));

    QColor dashSwatch = kSever;
    dashSwatch.setAlpha(190);
    p.setPen(QPen(dashSwatch, 1.2, Qt::DashLine));
    p.drawLine(QPointF(panel.left() + 108.0, panel.top() + 19.0),
               QPointF(panel.left() + 126.0, panel.top() + 19.0));
    p.setPen(kTag);
    p.drawText(QRectF(panel.left() + 132.0, panel.top() + 10.0, 80.0, 18.0),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("截断"));

    // 右上角：管型
    QString typeText = hasSever2 ? QStringLiteral("三段管 · 2 处截断")
                                 : hasSever1 ? QStringLiteral("两段管 · 1 处截断")
                                             : QStringLiteral("未分段的单段管");
    p.setPen(kHint);
    p.drawText(QRectF(panel.right() - 218.0, panel.top() + 10.0, 200.0, 18.0),
               Qt::AlignRight | Qt::AlignVCenter, typeText);
}
