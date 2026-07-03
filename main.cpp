#include <QApplication>
#include <QFont>

#include "mainwindow.h"
#include "annotationcanvas.h"
#include "categorymanager.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 注册 DetectionBox 元类型 (用于 Qt::QueuedConnection signal/slot)
    qRegisterMetaType<DetectionBox>();
    qRegisterMetaType<QList<DetectionBox>>();

    // 初始化类别管理器
    CategoryManager::instance().load();
    CategoryManager::instance().ensureDefault();

    app.setApplicationName(QStringLiteral("自行车标注工具"));
    app.setOrganizationName(QStringLiteral("WorkBuddy"));

    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPointSize(10);
    app.setFont(font);

    MainWindow window;
    window.show();

    return app.exec();
}
