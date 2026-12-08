#include "MainWindow.hpp"

#include "controller/TaskController.hpp"
#include "view/TasksPage/TasksPage.hpp"

#include <QMessageBox>

MainWindow::MainWindow(TaskController *controller, QWidget *parent)
    : QMainWindow(parent), controller_(controller)
{
    setWindowTitle(QStringLiteral("HouseM"));
    resize(1100, 720);
    setMinimumSize(1000, 560);

    setCentralWidget(new TasksPage(controller_, this));

    // Erros do núcleo (prazo no passado, título vazio...) viram um aviso.
    connect(controller_, &TaskController::errorOccurred, this, [this](const QString &message) {
        QMessageBox::warning(this, QStringLiteral("HouseM"), message);
    });
}
