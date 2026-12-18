#include "window.h"

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("QuickPath");
    QCoreApplication::setApplicationName("QuickPath");
    QString dir=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    Store store;
    if (!QDir().mkpath(dir) || !store.open(QDir(dir).filePath("quickpath.sqlite"))) {
        QMessageBox::critical(nullptr,"数据库错误","无法初始化数据库："+store.error()+"\n"+dir);
        return 1;
    }
    MainWindow window(store);
    window.show();
    return app.exec();
}
