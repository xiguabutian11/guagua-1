#include "guagua.h"
#include "Theme.h"
#include <QtWidgets/QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    applyDarkTheme(app);

    guagua window;
    window.show();
    return app.exec();
}
