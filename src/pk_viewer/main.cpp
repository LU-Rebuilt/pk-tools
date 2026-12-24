#include "main_window.h"
#include "appearance.h"
#include <QApplication>
#include <QFileInfo>
#include <QMenuBar>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName("LU-Rebuilt");
    app.setApplicationName("PkViewer");

    qt_common::applyAppearance();  // before the window is made
    pk_viewer::MainWindow window;
    qt_common::addAppearanceMenu(window.menuBar());
    window.show();

    if (argc > 1) {
        // A directory argument opens it as a folder of loose .sd0 files (the same
        // path as the "Open SD0 Folder..." menu action); a file argument opens it
        // as a PK archive.
        QString arg = QString::fromUtf8(argv[1]);
        if (QFileInfo(arg).isDir()) {
            window.loadSd0Folder(arg);
        } else {
            window.openFile(arg);
        }
    }

    return app.exec();
}
