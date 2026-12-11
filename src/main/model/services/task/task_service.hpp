#ifndef TASK_SERVICE_HPP
#define TASK_SERVICE_HPP

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../repository/task_repository.hpp"
#include "../../entities/task/task.hpp"

namespace task_service {

// Lançada quando uma operação exige uma tarefa que não existe no repositório.
class TaskNotFoundException : public std::runtime_error {
public:
    explicit TaskNotFoundException(const task::TaskId& id)
        : std::runtime_error("Task not found: " + id.value()) {}
};

// ---------------------------------------------------------------------------
// TaskService: Serviço de aplicação
// Orquestra os casos de uso sobre Task, delegando a persistência a uma
// abstração (ITaskRepository) e as regras de negócio à própria entidade.
// O relógio é injetável para tornar o comportamento determinístico.
// ---------------------------------------------------------------------------
class TaskService {
public:
    using Clock = task::Task::Clock;
    using TimePoint = task::Task::TimePoint;
    using NowProvider = std::function<TimePoint()>;

    // Lança std::invalid_argument se o repositório for nulo.
    explicit TaskService(std::shared_ptr<task_repository::ITaskRepository> repository,
                         NowProvider nowProvider = [] { return Clock::now(); });

    // Criação
    task::Task createTask(task::TaskId id,
                          std::string title,
                          std::string description,
                          task::Priority priority,
                          std::optional<TimePoint> deadline = std::nullopt);

    // Transições de estado
    task::Task startTask(const task::TaskId& id);
    task::Task completeTask(const task::TaskId& id);

    // Atualizações
    task::Task updateTaskTitle(const task::TaskId& id, std::string newTitle);
    task::Task updateTaskDescription(const task::TaskId& id, std::string newDescription);
    task::Task updateTaskPriority(const task::TaskId& id, task::Priority newPriority);
    task::Task updateTaskDeadline(const task::TaskId& id, std::optional<TimePoint> newDeadline);

    // Exclusão
    // Remove a tarefa do repositório. Lança TaskNotFoundException se ela não existir.
    // Não mexe em dependências: isso é responsabilidade do DependencyService.
    void deleteTask(const task::TaskId& id);

    // Consultas
    std::optional<task::Task> getTaskById(const task::TaskId& id) const;
    std::vector<task::Task> listAllTasks() const;
    std::vector<task::Task> listPendingTasks() const;
    std::vector<task::Task> listCompletedTasks() const;
    std::vector<task::Task> listOverdueTasks() const;

private:
    using Mutation = std::function<void(task::Task&, TimePoint)>;

    // Carrega a tarefa, aplica a mutação, persiste e retorna o resultado.
    task::Task modifyTask(const task::TaskId& id, const Mutation& mutation);

    std::vector<task::Task> listWhere(const std::function<bool(const task::Task&)>& predicate) const;

    std::shared_ptr<task_repository::ITaskRepository> repository_;
    NowProvider nowProvider_;
};

}  // namespace task_service

#endif // TASK_SERVICE_HPP