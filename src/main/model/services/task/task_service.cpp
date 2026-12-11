#include "task_service.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace task_service {

TaskService::TaskService(std::shared_ptr<task_repository::ITaskRepository> repository,
                         NowProvider nowProvider)
    : repository_(std::move(repository)), nowProvider_(std::move(nowProvider)) {
    if (!repository_) {
        throw std::invalid_argument("TaskService: repository must not be null");
    }
    if (!nowProvider_) {
        throw std::invalid_argument("TaskService: nowProvider must not be empty");
    }
}

// ----------------------------- Criação -------------------------------------

task::Task TaskService::createTask(task::TaskId id,
                                   std::string title,
                                   std::string description,
                                   task::Priority priority,
                                   std::optional<TimePoint> deadline) {
    task::Task task = task::Task::create(std::move(id),
                                         std::move(title),
                                         std::move(description),
                                         std::move(priority),
                                         std::move(deadline),
                                         nowProvider_());
    repository_->add(task);
    return task;
}

// ------------------------- Transições de estado ----------------------------

task::Task TaskService::startTask(const task::TaskId& id) {
    return modifyTask(id, [](task::Task& task, TimePoint now) { task.start(now); });
}

task::Task TaskService::completeTask(const task::TaskId& id) {
    return modifyTask(id, [](task::Task& task, TimePoint now) { task.complete(now); });
}

// ----------------------------- Atualizações --------------------------------

task::Task TaskService::updateTaskTitle(const task::TaskId& id, std::string newTitle) {
    return modifyTask(id, [&newTitle](task::Task& task, TimePoint now) {
        task.updateTitle(std::move(newTitle), now);
    });
}

task::Task TaskService::updateTaskDescription(const task::TaskId& id, std::string newDescription) {
    return modifyTask(id, [&newDescription](task::Task& task, TimePoint now) {
        task.updateDescription(std::move(newDescription), now);
    });
}

task::Task TaskService::updateTaskPriority(const task::TaskId& id, task::Priority newPriority) {
    return modifyTask(id, [newPriority](task::Task& task, TimePoint now) {
        task.updatePriority(newPriority, now);
    });
}

task::Task TaskService::updateTaskDeadline(const task::TaskId& id,
                                             std::optional<TimePoint> newDeadline) {
    return modifyTask(id, [newDeadline](task::Task& task, TimePoint now) {
        task.updateDeadline(newDeadline, now);
    });
}

// ------------------------------- Exclusão ----------------------------------

void TaskService::deleteTask(const task::TaskId& id) {
    if (!repository_->remove(id)) {
        throw TaskNotFoundException(id);
    }
}

// ------------------------------- Consultas ---------------------------------

std::optional<task::Task> TaskService::getTaskById(const task::TaskId& id) const {
    return repository_->findById(id);
}

std::vector<task::Task> TaskService::listAllTasks() const {
    return repository_->findAll();
}

std::vector<task::Task> TaskService::listPendingTasks() const {
    return listWhere([](const task::Task& task) { return task.isPending(); });
}

std::vector<task::Task> TaskService::listCompletedTasks() const {
    return listWhere([](const task::Task& task) { return task.isCompleted(); });
}

std::vector<task::Task> TaskService::listOverdueTasks() const {
    // O "agora" é capturado uma única vez para que todas as tarefas
    // sejam avaliadas contra o mesmo instante.
    const TimePoint now = nowProvider_();
    return listWhere([now](const task::Task& task) { return task.isOverdue(now); });
}

// ------------------------------- Privados ----------------------------------

task::Task TaskService::modifyTask(const task::TaskId& id, const Mutation& mutation) {
    std::optional<task::Task> found = repository_->findById(id);
    if (!found) {
        throw TaskNotFoundException(id);
    }

    task::Task task = std::move(*found);
    mutation(task, nowProvider_());
    repository_->update(task);
    return task;
}

std::vector<task::Task> TaskService::listWhere(
    const std::function<bool(const task::Task&)>& predicate) const {
    std::vector<task::Task> all = repository_->findAll();
    std::vector<task::Task> result;
    result.reserve(all.size());
    std::copy_if(std::make_move_iterator(all.begin()),
                 std::make_move_iterator(all.end()),
                 std::back_inserter(result),
                 predicate);
    return result;
}

}  // namespace task_service