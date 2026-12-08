#include "DispersionChartView.h"

#include <QPainter>
#include <QPainterPath>
#include <QStringList>
#include <QtMath>
#include <algorithm>

namespace {
const QColor kPanel      = QColor(0x1F, 0x26, 0x32);   // 卡片底色（同 QGroupBox）
const QColor kPanelEdge  = QColor(0x2A, 0x33, 0x42);
const QColor kGrid       = QColor(0x2E, 0x39, 0x49);   // 网格虚线
const QColor kAxis       = QColor(0x3D, 0x4A, 0x5C);   // 坐标轴
const QColor kTickText   = QColor(0x8A, 0x94, 0xA6);   // 刻度数字
const QColor kTitleText  = QColor(0xE6, 0xEB, 0xF2);
const QColor kEmptyText  = QColor(0x55, 0x60, 0x73);
const QColor kCaption    = QColor(0x6B, 0x76, 0x87);   // 轴说明文字

// 1-2-5 步长，让刻度是"整数感"的数
double niceStep(double raw)
{
    if (raw <= 0.0) return 1.0;
    const double mag  = std::pow(10.0, std::floor(std::log10(raw)));
    const double norm = raw / mag;
    const double n    = norm < 1.5 ? 1.0 : norm < 3.5 ? 2.0 : norm < 7.5 ? 5.0 : 10.0;
    return n * mag;
}

QString tickText(double v)
{
    return QString::number(v, 'g', 3);
}
} // namespace

DispersionChartView::DispersionChartView(const QString& title, const QString& yAxisLabel,
                                         const QColor& lineColor, QWidget* parent)
    : QWidget(parent), m_title(title), m_yLabel(yAxisLabel), m_line(lineColor)
{
    setAttribute(Qt::WA_NoSystemBackground);
}

void DispersionChartView::setData(const QVector<QPointF>& pts)
{
    m_pts = pts;
    update();
}

void DispersionChartView::setFreqRange(double fmin, double fmax)
{
    const double a = qMin(fmin, fmax), b = qMax(fmin, fmax);
    const bool ok = b > a && b > 0.0;       // 两个值都有效（空输入会解析成 0）
    if (ok == m_hasRange && (!ok || (a == m_fmin && b == m_fmax)))
        return;                              // 无变化不重绘（200ms 轮询会反复调用）
    m_hasRange = ok;
    if (ok) { m_fmin = a; m_fmax = b; }
    update();
}

void DispersionChartView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // ---- 卡片 ----
    QRectF panel = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(kPanelEdge, 1.0));
    p.setBrush(kPanel);
    p.drawRoundedRect(panel, 10, 10);

    // ---- 标题 ----
    QFont fTitle("Microsoft YaHei UI");
    fTitle.setPixelSize(15);
    fTitle.setBold(true);
    p.setFont(fTitle);
    p.setPen(kTitleText);
    p.drawText(QRectF(panel.left() + 16, panel.top() + 10, panel.width() - 32, 20),
               Qt::AlignLeft | Qt::AlignVCenter, m_title);

    // ---- 右上角：工作频带说明 ----
    if (m_hasRange) {
        QFont fBand("Microsoft YaHei UI");
        fBand.setPixelSize(11);
        p.setFont(fBand);
        p.setPen(QColor(0x3D, 0xD6, 0x8C));
        p.drawText(QRectF(panel.left(), panel.top() + 10, panel.width() - 16, 20),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QStringLiteral("工作频带 %1 – %2 GHz")
                       .arg(m_fmin, 0, 'f', 1).arg(m_fmax, 0, 'f', 1));
    }

    // ---- 绘图区 ----
    const QRectF plot(panel.left() + 56.0, panel.top() + 42.0,
                      panel.width() - 56.0 - 20.0, panel.height() - 42.0 - 44.0);
    if (plot.width() < 60.0 || plot.height() < 40.0) return;

    if (m_pts.size() < 2) {
        QFont fEmpty("Microsoft YaHei UI");
        fEmpty.setPixelSize(13);
        p.setFont(fEmpty);
        p.setPen(kEmptyText);
        p.drawText(plot, Qt::AlignCenter,
                   m_emptyText.isEmpty()
                       ? QStringLiteral("暂无数据\n运行仿真后自动加载")
                       : m_emptyText);
        return;
    }

    // ---- 数据范围（5% 留白；退化区间自动扩展） ----
    double xmin = 1e300, xmax = -1e300, ymin = 1e300, ymax = -1e300;
    for (const QPointF& d : m_pts) {
        xmin = std::min(xmin, d.x()); xmax = std::max(xmax, d.x());
        ymin = std::min(ymin, d.y()); ymax = std::max(ymax, d.y());
    }
    if (xmax - xmin < 1e-9) { xmax += 0.5; xmin -= 0.5; }
    if (m_hasX) {   // 与其他图共用频率轴：取并集，避免上下两组曲线尺度不一致
        xmin = std::min(xmin, m_xMin);
        xmax = std::max(xmax, m_xMax);
    }
    if (ymax - ymin < 1e-9) { const double e = std::max(1e-3, qAbs(ymax) * 0.1); ymax += e; ymin -= e; }
    const double xPad = (xmax - xmin) * 0.05, yPad = (ymax - ymin) * 0.08;
    xmin -= xPad; xmax += xPad; ymin -= yPad; ymax += yPad;

    // ---- 映射 ----
    auto toPx = [&](const QPointF& d) {
        return QPointF(plot.left()   + (d.x() - xmin) / (xmax - xmin) * plot.width(),
                       plot.bottom() - (d.y() - ymin) / (ymax - ymin) * plot.height());
    };

    // ---- 网格 + 刻度 ----
    QFont fTick("Microsoft YaHei UI");
    fTick.setPixelSize(11);
    p.setFont(fTick);
    p.setPen(kTickText);

    // 横轴：固定 1 GHz 间隔（范围过宽时才退回 1-2-5 步长，避免刻度挤满）
    double xStep = 1.0;
    if ((xmax - xmin) / 1.0 > 14.0)
        xStep = niceStep((xmax - xmin) / 8.0);
    for (double v = std::ceil(xmin / xStep) * xStep; v <= xmax + 1e-12; v += xStep) {
        const double x = plot.left() + (v - xmin) / (xmax - xmin) * plot.width();
        QPen gp(kGrid, 1.0, Qt::DashLine); gp.setDashPattern({ 3, 4 });
        p.setPen(gp); p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        p.setPen(kTickText);
        p.drawText(QRectF(x - 30, plot.bottom() + 4, 60, 14),
                   Qt::AlignCenter, tickText(v));
    }
    const double yStep = niceStep((ymax - ymin) / 4.0);
    for (double v = std::ceil(ymin / yStep) * yStep; v <= ymax + 1e-12; v += yStep) {
        const double y = plot.bottom() - (v - ymin) / (ymax - ymin) * plot.height();
        QPen gp(kGrid, 1.0, Qt::DashLine); gp.setDashPattern({ 3, 4 });
        p.setPen(gp);
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(kTickText);
        p.drawText(QRectF(plot.left() - 50, y - 8, 44, 16),
                   Qt::AlignRight | Qt::AlignVCenter, tickText(v));
    }

    // ---- 坐标轴 ----
    p.setPen(QPen(kAxis, 1.2));
    p.drawLine(QPointF(plot.left(), plot.top()),    QPointF(plot.left(),  plot.bottom()));
    p.drawLine(QPointF(plot.left(), plot.bottom()), QPointF(plot.right(), plot.bottom()));

    // ---- 轴说明 ----
    QFont fCap("Microsoft YaHei UI");
    fCap.setPixelSize(11);
    p.setFont(fCap);
    p.setPen(kCaption);
    p.drawText(QRectF(plot.left(), plot.bottom() + 20, plot.width(), 16),
               Qt::AlignCenter, QStringLiteral("频率 f (GHz)"));
    p.save();
    p.translate(panel.left() + 18, plot.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-60, -8, 120, 16), Qt::AlignCenter, m_yLabel);
    p.restore();

    // ---- 曲线（光晕 + 主线）：工作频带外的部分整体淡化 ----
    QPainterPath path;
    path.moveTo(toPx(m_pts.first()));
    for (int i = 1; i < m_pts.size(); ++i)
        path.lineTo(toPx(m_pts[i]));

    const QColor kBand(0x3D, 0xD6, 0x8C);   // 工作频带高亮色（绿，与其他标记色不冲突）
    const bool hasBand = m_hasRange && m_fmax > m_pts.first().x() && m_fmin < m_pts.last().x();

    p.setBrush(Qt::NoBrush);
    if (hasBand) {
        QColor base = m_line; base.setAlpha(80);
        QColor halo = base;   halo.setAlpha(30);
        p.setPen(QPen(halo, 5.0));
        p.drawPath(path);
        p.setPen(QPen(base, 1.6));
        p.drawPath(path);
    } else {
        QColor glow = m_line; glow.setAlpha(50);
        p.setPen(QPen(glow, 5.5));
        p.drawPath(path);
        p.setPen(QPen(m_line, 2.0));
        p.drawPath(path);
    }

    double xa = 0.0, xb = 0.0;              // 频带边界的像素坐标
    if (hasBand) {
        xa = plot.left() + (qMax(m_fmin, xmin) - xmin) / (xmax - xmin) * plot.width();
        xb = plot.left() + (qMin(m_fmax, xmax) - xmin) / (xmax - xmin) * plot.width();

        // 带内：用高亮色重画（裁剪到频带区间，折线自然被切断）
        p.save();
        p.setClipRect(QRectF(xa, plot.top(), xb - xa, plot.height()));
        QColor halo = kBand; halo.setAlpha(70);
        p.setPen(QPen(halo, 6.0));
        p.drawPath(path);
        p.setPen(QPen(kBand, 2.8));
        p.drawPath(path);
        p.restore();

        // 频带边界虚线
        QColor line = kBand; line.setAlpha(150);
        QPen bp(line, 1.2, Qt::DashLine);
        bp.setDashPattern({ 4, 4 });
        p.setPen(bp);
        p.drawLine(QPointF(xa, plot.top()), QPointF(xa, plot.bottom()));
        p.drawLine(QPointF(xb, plot.top()), QPointF(xb, plot.bottom()));

        // 频带端点的纵坐标：线性插值
        auto yAt = [&](double f) {
            if (f <= m_pts.first().x()) return m_pts.first().y();
            if (f >= m_pts.last().x())  return m_pts.last().y();
            for (int i = 1; i < m_pts.size(); ++i) {
                if (m_pts[i].x() >= f) {
                    const QPointF& a = m_pts[i - 1];
                    const QPointF& b = m_pts[i];
                    const double t = (f - a.x()) / (b.x() - a.x());
                    return a.y() + t * (b.y() - a.y());
                }
            }
            return m_pts.last().y();
        };

        // 端点像素位置（仅数据范围内的端点才标）
        struct EndPt { double f; double y; QPointF px; };
        QVector<EndPt> ends;
        auto collect = [&](double f) {
            if (f < m_pts.first().x() - 1e-9 || f > m_pts.last().x() + 1e-9) return;
            const double yv = yAt(f);
            ends.append(EndPt{ f, yv, toPx(QPointF(f, yv)) });
        };
        collect(m_fmin);
        collect(m_fmax);

        // 投影线：端点 → 纵轴（水平虚线）；纵向边界虚线已在上方画好
        QColor gl = kBand; gl.setAlpha(105);
        QPen gp(gl, 1.0, Qt::DashLine);
        gp.setDashPattern({ 3, 3 });
        p.setPen(gp);
        for (const EndPt& e : ends)
            p.drawLine(QPointF(plot.left(), e.px.y()), QPointF(e.px.x(), e.px.y()));

        // 端点圆点
        p.setPen(QPen(kPanel, 1.5));
        p.setBrush(kBand);
        for (const EndPt& e : ends)
            p.drawEllipse(e.px, 4.0, 4.0);

        // ---- 端点值投影到坐标轴：x 轴标频率、y 轴标数值 ----
        QFont fEnd("Microsoft YaHei UI");
        fEnd.setPixelSize(11);
        fEnd.setBold(true);
        p.setFont(fEnd);
        const QFontMetricsF fm(fEnd);

        // y 轴：右对齐在刻度列，两个值靠得太近时下移避让
        QVector<double> usedYc;
        for (const EndPt& e : ends) {
            double cy = e.px.y() - 8.0;
            for (double u : usedYc)
                if (qAbs(u - cy) < 15.0) cy = u + 17.0;
            cy = qBound(plot.top(), cy, plot.bottom() - 16.0);
            usedYc << cy;

            const QString txt = QString::number(e.y, 'g', 4);
            const double tw = fm.horizontalAdvance(txt) + 12.0;
            const QRectF box(plot.left() - 8.0 - tw, cy, tw, 16.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x14, 0x18, 0x1F, 232));
            p.drawRoundedRect(box, 3, 3);
            p.setPen(kBand);
            p.drawText(box, Qt::AlignCenter, txt);
        }

        // x 轴：居中贴在图下方，两个标签靠得太近时右移避让
        double prevRight = -1e9;
        for (const EndPt& e : ends) {
            const QString txt = QString::number(e.f, 'f', 2);
            const double tw = fm.horizontalAdvance(txt) + 12.0;
            QRectF box(e.px.x() - tw / 2.0, plot.bottom() + 3.0, tw, 16.0);
            if (box.left() < prevRight + 2.0)   box.moveLeft(prevRight + 2.0);
            if (box.left() < plot.left() - 12.0)     box.moveLeft(plot.left() - 12.0);
            if (box.right() > plot.right() + 12.0)   box.moveRight(plot.right() + 12.0);
            prevRight = box.right();

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x14, 0x18, 0x1F, 232));
            p.drawRoundedRect(box, 3, 3);
            p.setPen(kBand);
            p.drawText(box, Qt::AlignCenter, txt);
        }
    }

    // ---- 频带端点超出色散数据范围时的提示（不画端点，明确告知原因） ----
    if (m_hasRange) {
        const double dfirst = m_pts.first().x(), dlast = m_pts.last().x();
        const bool loBad = m_fmin < dfirst - 1e-9;
        const bool hiBad = m_fmax > dlast + 1e-9;
        if (loBad || hiBad) {
            QStringList bad;
            if (loBad) bad << QString::number(m_fmin, 'f', 2);
            if (hiBad) bad << QString::number(m_fmax, 'f', 2);
            const QString txt = QStringLiteral("%1 GHz 超出色散数据范围（%2 – %3）")
                .arg(bad.join(QStringLiteral(" / ")))
                .arg(dfirst, 0, 'f', 1).arg(dlast, 0, 'f', 1);

            QFont fWarn("Microsoft YaHei UI");
            fWarn.setPixelSize(11);
            fWarn.setBold(true);
            p.setFont(fWarn);
            const QFontMetricsF fm(fWarn);
            const double tw = fm.horizontalAdvance(txt) + 16.0, th = 20.0;
            QRectF box(plot.left() + 8.0, plot.top() + 6.0, tw, th);
            if (box.right() > plot.right() - 4.0) box.setWidth(plot.width() - 12.0);

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x2B, 0x21, 0x12, 225));
            p.drawRoundedRect(box, 5, 5);
            p.setPen(QColor(0xFF, 0xC5, 0x3D));
            p.drawText(box, Qt::AlignCenter, txt);
        }
    }

    // ---- 数据点（点数不多时才画，避免糊成一条粗线） ----
    if (m_pts.size() <= 60) {
        for (const QPointF& d : m_pts) {
            const bool inBand = hasBand && d.x() >= m_fmin && d.x() <= m_fmax;
            QColor c = inBand ? kBand : m_line;
            if (hasBand && !inBand) c.setAlpha(90);
            p.setPen(QPen(kPanelEdge, 1.0));
            p.setBrush(c);
            p.drawEllipse(toPx(d), inBand ? 3.0 : 2.6, inBand ? 3.0 : 2.6);
        }
    }
}
