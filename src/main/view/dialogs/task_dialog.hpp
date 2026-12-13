#ifndef TASKDIALOG_HPP
#define TASKDIALOG_HPP

#include <optional>
#include <vector>

#include <QDateTime>
#include <QDialog>
#include <QString>
#include <QStringList>

#include "../../model/entities/task/task.hpp"

class QButtonGroup;
class QCheckBox;
class QDateTimeEdit;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QWidget;
class QCompleter;

// Formulário usado para criar e para editar uma tarefa.
class TaskDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TaskDialog(QWidget *parent = nullptr);

    // Preenche o formulário para edição.
    void setTask(const task::Task &task);
    void setTitleSuggestions(const QStringList &suggestions);

    // Tarefas que podem ser pré-requisito (marcadas as que já são).
    void setPrerequisiteChoices(const std::vector<task::Task> &choices,
                                const QStringList &selectedIds);

    QString title() const;
    QString description() const;
    task::Priority priority() const;
    std::optional<QDateTime> deadline() const;
    QStringList prerequisites() const;

    void accept() override;

private:
    QFormLayout *form_;
    QListWidget *prerequisiteList_;
    QLineEdit *titleEdit_;
    QPlainTextEdit *descriptionEdit_;
    QButtonGroup *priorityGroup_;
    QCheckBox *deadlineCheck_;
    QDateTimeEdit *deadlineEdit_;
    QLabel *errorLabel_;
};

#endif // TASKDIALOG_HPP
