#include <QApplication>

#include "controller/TaskController.hpp"
#include "view/MainWindow/MainWindow.hpp"
#include "view/Theme/Theme.hpp"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("HouseM");
    app.setStyleSheet(Theme::styleSheet());

    // O controller precisa viver mais que a janela.
    TaskController controller;
    MainWindow window(&controller);
    window.show();

    return app.exec();
}
