#include <QApplication>
#include <QImage>
#include <QPainter>

#include "CrossSectionView.h"

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    double Ra = 0.719802, Rb = 0.944646, del = 0.266313;
    double Rc = 2.623184, Rg = 1.387784, fir = 60.0;

    // 用法: preview.exe out.png [Ra Rb del Rc Rg fir]
    const QString out = (argc > 1) ? QString::fromLocal8Bit(argv[1])
                                   : QStringLiteral("cross.png");
    if (argc >= 8) {
        Ra  = atof(argv[2]);
        Rb  = atof(argv[3]);
        del = atof(argv[4]);
        Rc  = atof(argv[5]);
        Rg  = atof(argv[6]);
        fir = atof(argv[7]);
    }

    QImage img(620, 620, QImage::Format_ARGB32_Premultiplied);
    img.fill(QColor(0x14, 0x18, 0x1F));

    CrossSectionView v;
    v.resize(620, 620);
    v.setData(Ra, Rb, del, Rc, Rg, fir);

    QPainter p(&img);
    v.render(&p);
    p.end();

    img.save(out);
    return 0;
}
