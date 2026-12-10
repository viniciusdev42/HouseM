#ifndef TaskPage_HPP
#define TaskPage_HPP

#include <QString>
#include <QWidget>

#include "../../model/entities/task/task.hpp"

class QButtonGroup;
class QComboBox;
class QCompleter;
class QFrame;
class QLineEdit;
class QPushButton;
class QStringListModel;
class QVBoxLayout;
class TaskController;

// Tela única do app: busca, filtros por situação e prioridade e a lista de
// tarefas da casa (criar, iniciar, concluir, editar e excluir).
class TaskPage : public QWidget
{
    Q_OBJECT

public:
    explicit TaskPage(TaskController *controller, QWidget *parent = nullptr);

private slots:
    void refresh();
    void updateSuggestions(const QString &text);

private:
    static constexpr int kStatusFilters = 5;

    void buildUi();
    QFrame *makeCard(const task::Task &task, bool isNext);
    void createTask();
    void editTask(const QString &id);
    void deleteTask(const QString &id, const QString &title);
    bool confirmSimilar(const QString &title, const QString &ignoreId);

    TaskController *controller_;

    QLineEdit *searchEdit_ = nullptr;
    QButtonGroup *statusGroup_ = nullptr;
    QButtonGroup *priorityGroup_ = nullptr;
    QPushButton *statusButtons_[kStatusFilters] = {};
    QComboBox *sortBox_ = nullptr;
    QComboBox *dueBox_ = nullptr;
    QCompleter *completer_ = nullptr;
    QStringListModel *completerModel_ = nullptr;
    QVBoxLayout *listLayout_ = nullptr;
    QString nextId_;

    int statusFilter_ = 0;    // 0 todas, 1 pendentes, 2 em andamento, 3 concluídas, 4 atrasadas
    int priorityFilter_ = -1; // -1 todas, senão o valor de task::Priority
};

#endif // TaskPage_HPP
