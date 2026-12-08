#ifndef TASKFORMAT_HPP
#define TASKFORMAT_HPP

#include <QString>

#include "model/entities/task/task.hpp"

// Textos usados para mostrar uma Task na interface (as cores ficam em Theme).
namespace TaskFormat {

QString priorityText(task::Priority priority);
QString statusText(task::Status status);

// "Hoje, 18:00", "Amanhã, 09:00", "20/11, 14:30", "Atrasada · 10/11 08:00"
// ou "Sem prazo".
QString deadlineText(const task::Task &task);

// Valor da propriedade "state" do rótulo de prazo: "overdue", "today" ou "normal".
QString deadlineState(const task::Task &task);

} // namespace TaskFormat

#endif // TASKFORMAT_HPP
