#include <QApplication>

#include "controller/task_controller.hpp"
#include "view/windows/main_window.hpp"
#include "view/theme/theme.hpp"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("HouseM");
    app.setStyleSheet(theme::styleSheet());

    // O controller precisa viver mais que a janela.
    TaskController controller;
    MainWindow window(&controller);
    window.show();

    return app.exec();
}
