#include "task_format.hpp"

#include "../../controller/task_controller.hpp"

#include <QDate>
#include <QDateTime>

namespace task_format {

QString priorityText(task::Priority priority)
{
    switch (priority) {
    case task::Priority::Low:      return QStringLiteral("Baixa");
    case task::Priority::Medium:   return QStringLiteral("Média");
    case task::Priority::High:     return QStringLiteral("Alta");
    case task::Priority::Critical: return QStringLiteral("Urgente");
    }
    return {};
}

QString statusText(task::Status status)
{
    switch (status) {
    case task::Status::Pending:    return QStringLiteral("Pendente");
    case task::Status::InProgress: return QStringLiteral("Em andamento");
    case task::Status::Completed:  return QStringLiteral("Concluída");
    }
    return {};
}

QString deadlineText(const task::Task &task)
{
    if (!task.deadline())
        return QStringLiteral("Sem prazo");

    const QDateTime when = TaskController::toQDateTime(*task.deadline());

    if (task.isOverdue())
        return QStringLiteral("Atrasada · %1").arg(when.toString(QStringLiteral("dd/MM HH:mm")));

    const qint64 days = QDate::currentDate().daysTo(when.date());
    const QString time = when.toString(QStringLiteral("HH:mm"));
    if (days == 0)
        return QStringLiteral("Hoje, %1").arg(time);
    if (days == 1)
        return QStringLiteral("Amanhã, %1").arg(time);
    return when.toString(QStringLiteral("dd/MM, HH:mm"));
}

QString deadlineState(const task::Task &task)
{
    if (!task.deadline())
        return QStringLiteral("normal");
    if (task.isOverdue())
        return QStringLiteral("overdue");
    if (!task.isCompleted()
        && TaskController::toQDateTime(*task.deadline()).date() == QDate::currentDate()) {
        return QStringLiteral("today");
    }
    return QStringLiteral("normal");
}

} // namespace task_format
