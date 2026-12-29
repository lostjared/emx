#include"main_window.hpp"
#include<QApplication>
#include<QTimer>

int main(int argc, char **argv) {

    QApplication app(argc, argv);
    MainWindow main_window;
    main_window.show();
    if (app.arguments().contains("--smoke-test"))
        QTimer::singleShot(100, &app, &QApplication::quit);
    return app.exec();
}
