#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include <QMainWindow>

class TaskController;

// Janela principal: uma única tela com a lista de tarefas da casa.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(TaskController *controller, QWidget *parent = nullptr);

private:
    TaskController *controller_;
};

#endif // MAINWINDOW_HPP
