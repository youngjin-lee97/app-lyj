#include <QtWidgets/QApplication>
#include "ptwindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    PtWindow w;
    w.resize(980, 620);
    w.show();
    return app.exec();
}
