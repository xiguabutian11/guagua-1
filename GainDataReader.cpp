#include "GainDataReader.h"

#include <QFile>
#include <QCryptographicHash>
#include <QRegularExpression>

#include <Windows.h>

namespace {

// TAUAUTO 用 ofstream 直接写 std::string 字面量，在中文 Windows 上是 GBK。
// 先按 UTF-8 试解，出现替换字符再退回系统 ANSI 代码页。
QString decodeBytes(const QByteArray& raw)
{
    const QString utf8 = QString::fromUtf8(raw);
    if (!utf8.contains(QChar(0xFFFD)))
        return utf8;

    const int n = MultiByteToWideChar(CP_ACP, 0, raw.constData(), raw.size(), nullptr, 0);
    if (n <= 0)
        return utf8;

    QVector<wchar_t> buf(n);
    MultiByteToWideChar(CP_ACP, 0, raw.constData(), raw.size(), buf.data(), n);
    return QString::fromWCharArray(buf.constData(), n);
}

const QRegularExpression& numRe()
{
    // 不带符号：gain_data.txt 里的数值全为正，而区间写作 "22.16mm--28.16mm"，
    // 若允许前导 '-' 会把分隔符当成负号，得到 -28.16。
    static const QRegularExpression re(
        QStringLiteral("\\d+(?:\\.\\d+)?(?:[eE][-+]?\\d+)?"));
    return re;
}

// 取第一个数字，失败时 ok=false
double firstNumber(const QString& s, bool* ok = nullptr)
{
    const auto m = numRe().match(s);
    if (!m.hasMatch()) {
        if (ok) *ok = false;
        return 0.0;
    }
    if (ok) *ok = true;
    return m.captured(0).toDouble();
}

// 取前 count 个数字
QVector<double> numbers(const QString& s, int count = -1)
{
    QVector<double> out;
    auto it = numRe().globalMatch(s);
    while (it.hasNext()) {
        const auto m = it.next();
        out.append(m.captured(0).toDouble());
        if (count > 0 && out.size() >= count) break;
    }
    return out;
}

// "翼片内半径=2.49827 mm" → {"翼片内半径", "2.49827 mm"}
bool splitKeyValue(const QString& line, const QChar sep, QString* key, QString* val)
{
    const int i = line.indexOf(sep);
    if (i <= 0) return false;
    *key = line.left(i).trimmed();
    *val = line.mid(i + 1).trimmed();
    return true;
}

void computeStats(GainRecord& r)
{
    if (r.sweep.isEmpty()) return;

    double pMin = r.sweep.first().pout, pMax = pMin, pSum = 0;
    double gMin = r.sweep.first().gain, gMax = gMin, gSum = 0;
    for (const SweepRow& s : r.sweep) {
        pMin = qMin(pMin, s.pout);
        pMax = qMax(pMax, s.pout);
        pSum += s.pout;
        gMin = qMin(gMin, s.gain);
        gMax = qMax(gMax, s.gain);
        gSum += s.gain;
    }
    const double n = double(r.sweep.size());
    r.poutMin = pMin; r.poutMax = pMax; r.poutMean = pSum / n;
    r.gainMin = gMin; r.gainMax = gMax; r.gainMean = gSum / n;
}

} // namespace

GainParseResult readGainData(const QString& path)
{
    GainParseResult res;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        res.error = QStringLiteral("无法打开文件: %1").arg(path);
        return res;
    }
    const QByteArray raw = f.readAll();
    f.close();

    const QString text = decodeBytes(raw);
    const QStringList lines = text.split(QLatin1Char('\n'));

    GainRecord r;
    bool inSweep = false;
    bool anyField = false;

    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        line = line.trimmed();
        if (line.isEmpty()) continue;

        // ---- 扫频表：表头之后全是数值行 ----
        if (inSweep) {
            if (line.startsWith(QLatin1Char('#'))) continue;
            const QVector<double> v = numbers(line, 3);
            if (v.size() >= 3)
                r.sweep.append({ v[0], v[1], v[2] });
            continue;
        }
        if (line.startsWith(QLatin1Char('#')) && line.contains(QStringLiteral("频率"))) {
            inSweep = true;
            continue;
        }
        if (line.startsWith(QLatin1Char('#'))) continue;   // 其它注释/段标题

        // ---- 键值行 ----
        QString key, val;
        QChar sep;
        if      (line.contains(QLatin1Char(':'))) sep = QLatin1Char(':');
        else if (line.contains(QLatin1Char('：'))) sep = QLatin1Char('：');
        else if (line.contains(QLatin1Char('='))) sep = QLatin1Char('=');
        else continue;
        if (!splitKeyValue(line, sep, &key, &val)) continue;

        // 设计参数（实测写法：工作电压 / 工作频段 / 增益 / 输出功率）
        if (key.contains(QStringLiteral("工作电压"))) {
            r.goalV = firstNumber(val); anyField = true;
        }
        else if (key.contains(QStringLiteral("频段")) || key.contains(QStringLiteral("频率"))) {
            const QVector<double> v = numbers(val, 2);
            if (v.size() >= 2) { r.goalFmin = v[0]; r.goalFmax = v[1]; anyField = true; }
        }
        else if (key.contains(QStringLiteral("增益"))) {
            r.goalGain = firstNumber(val); anyField = true;
        }
        else if (key.contains(QStringLiteral("输出功率"))) {
            r.goalPout = firstNumber(val); anyField = true;
        }
        // 色散结构参数（实测写法：螺旋线内/外半径、螺距、屏蔽壳内径、翼片内半径、螺旋线宽度、翼片角度）
        else if (key.contains(QStringLiteral("螺旋线内半径"))) { r.ra    = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("螺旋线外半径"))) { r.rb    = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("螺距")))         { r.pitch = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("壳内径")))       { r.rc    = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("翼片内半径")))   { r.rg    = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("螺旋线宽度")))   { r.del   = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("翼片角度")))     { r.fir   = firstNumber(val); anyField = true; }
        // 管长 · 衰减 · 截断
        else if (key.contains(QStringLiteral("管长")))       { r.tubeLen = firstNumber(val); anyField = true; }
        else if (key.contains(QStringLiteral("一段衰减")))   { auto v = numbers(val, 2); if (v.size() == 2) { r.a1 = v[0]; r.b1 = v[1]; } }
        else if (key.contains(QStringLiteral("二段衰减")))   { auto v = numbers(val, 2); if (v.size() == 2) { r.c1 = v[0]; r.d1 = v[1]; } }
        else if (key.contains(QStringLiteral("三段衰减")))   { auto v = numbers(val, 2); if (v.size() == 2) { r.a2 = v[0]; r.b2 = v[1]; } }
        else if (key.contains(QStringLiteral("四段衰减")))   { auto v = numbers(val, 2); if (v.size() == 2) { r.c2 = v[0]; r.d2 = v[1]; } }
        // 截断：实测写法为「截断:28.16mm--32.16mm」和「第二个截断:0mm--0mm」，
        // 两行都含「截断」二字，必须先判「第二」再判裸「截断」，否则后者会被覆盖。
        // 每一处截断存区间的起点与终点（cut1/cut2 第一处，cut3/cut4 第二处）。
        else if (key.contains(QStringLiteral("截断"))) {
            const bool second = key.contains(QStringLiteral("第二"))
                             || key.contains(QStringLiteral("二段"));
            const QVector<double> v = numbers(val, 2);
            if (!v.isEmpty()) {
                if (second) { r.cut3 = v[0]; r.cut4 = v.size() > 1 ? v[1] : v[0]; }
                else        { r.cut1 = v[0]; r.cut2 = v.size() > 1 ? v[1] : v[0]; }
            }
        }
    }

    if (!anyField) {
        res.error = QStringLiteral("文件里没有识别到任何字段（可能正在写入）");
        return res;
    }
    if (r.pitch <= 0)
        r.warnings << QStringLiteral("缺少螺距字段");
    if (r.sweep.size() < 2)
        r.warnings << QStringLiteral("扫频表点数不足");

    computeStats(r);

    res.ok     = true;
    res.record = r;
    return res;
}

QString fileSha256(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();

    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return QString();
    return QString::fromLatin1(h.result().toHex());
}
