#ifndef SCHEDULER_SERVICE_HPP
#define SCHEDULER_SERVICE_HPP

#include <chrono>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "../../repository/task_repository.hpp"

namespace scheduler_service {

using Task = ::task::Task;
using TaskId = ::task::TaskId;
using Priority = ::task::Priority;

// ---------------------------------------------------------------------------
// ScheduledTask: visão de uma tarefa dentro do agendamento.
// Guarda um snapshot da Task (lido do repositório) e a prioridade "de
// agendamento". Essa prioridade começa igual à da Task, mas pode divergir após
// updateTaskPriority, que NÃO altera a entidade Task nem o repositório.
// ---------------------------------------------------------------------------
struct ScheduledTask {
    Task task;
    Priority priority;
};

// ---------------------------------------------------------------------------
// ScheduledTaskOrder: critério de ordenação do scheduler.
//   1. Maior prioridade (de agendamento) primeiro;
//   2. Menor prazo primeiro (tarefas sem prazo vêm depois das que têm);
//   3. Menor id (ordem lexicográfica do TaskId) como desempate.
// ---------------------------------------------------------------------------
struct ScheduledTaskOrder {
    bool operator()(const ScheduledTask& lhs, const ScheduledTask& rhs) const noexcept;
};

// ---------------------------------------------------------------------------
// SchedulerService: serviço que mantém as tarefas ordenadas.
//
// - As tarefas são obtidas do ITaskRepository injetado (somente leitura). O
//   scheduler nunca grava no repositório.
// - O repositório NÃO é de propriedade do scheduler e deve sobreviver a ele.
// - Trabalha sobre snapshots: mudanças feitas no repositório só aparecem após
//   refreshScheduler (ou rebuildSchedule).
// - Tarefas concluídas nunca entram no agendamento.
// - Não é thread-safe; sincronize externamente se necessário. (O repositório
//   em memória, por si só, já é thread-safe.)
// - Não é copiável (o índice interno guarda iteradores); é movível.
// ---------------------------------------------------------------------------
class SchedulerService {
public:
    using Repository = ::task_repository::ITaskRepository;
    using Clock = Repository::Clock;
    using TimePoint = Repository::TimePoint;
    using Duration = Clock::duration;

    static constexpr std::chrono::hours kDefaultUrgencyWindow{24};

    explicit SchedulerService(const Repository& repository) noexcept : repository_(&repository) {}
    SchedulerService(const SchedulerService&) = delete;
    SchedulerService& operator=(const SchedulerService&) = delete;
    SchedulerService(SchedulerService&&) noexcept = default;
    SchedulerService& operator=(SchedulerService&&) noexcept = default;
    ~SchedulerService() = default;

    // Monta o agendamento inicial a partir do repositório. Exige scheduler
    // vazio (senão, std::logic_error). Ignora tarefas concluídas.
    void buildSchedule();

    // Descarta todo o agendamento atual (inclusive prioridades alteradas via
    // updateTaskPriority) e o reconstrói a partir do repositório.
    void rebuildSchedule();

    // Sincroniza o agendamento com o estado atual do repositório: remove as
    // tarefas que sumiram ou foram concluídas, inclui as novas e atualiza os
    // snapshots, PRESERVANDO as prioridades alteradas via updateTaskPriority.
    // Se a leitura do repositório falhar, o agendamento permanece intacto.
    void refreshScheduler();

    // Próxima tarefa disponível (pendente) na ordem de agendamento.
    std::optional<ScheduledTask> getNextTask() const;

    // Tarefas cuja prioridade de agendamento é 'priority', em ordem de agendamento.
    std::vector<ScheduledTask> getTaskByPriority(Priority priority) const;

    // Tarefas com prazo definido e menor ou igual a 'limit'.
    std::vector<ScheduledTask> getTaskByDeadline(TimePoint limit) const;

    // Tarefas urgentes: prioridade de agendamento Critical OU prazo menor ou
    // igual a now + urgencyWindow (inclui as já atrasadas).
    std::vector<ScheduledTask> getUrgentTasks(TimePoint now = Clock::now(),
                                              Duration urgencyWindow = kDefaultUrgencyWindow) const;

    // Tarefas atrasadas em 'now' (conforme Task::isOverdue).
    std::vector<ScheduledTask> getOverdueTasks(TimePoint now = Clock::now()) const;

    // Tarefas disponíveis para iniciar (pendentes), em ordem de agendamento.
    std::vector<ScheduledTask> getAvaliableTasks() const;

    // Altera a prioridade SOMENTE na estrutura de agendamento (a Task e o
    // repositório não mudam) e reposiciona a tarefa. Retorna false se o id
    // não está agendado.
    [[nodiscard]] bool updateTaskPriority(const TaskId& id, Priority newPriority);

    // Remove a tarefa do agendamento (não do repositório). Retorna false se o
    // id não está agendado.
    [[nodiscard]] bool removeTaskFromScheduler(const TaskId& id);

    std::size_t size() const noexcept { return storage_.ordered.size(); }
    bool empty() const noexcept { return storage_.ordered.empty(); }

private:
    using OrderedTasks = std::set<ScheduledTask, ScheduledTaskOrder>;

    // 'ordered' mantém a ordem; 'index' dá acesso O(log n) por id.
    // Mover/trocar std::set preserva a validade dos iteradores.
    struct Storage {
        OrderedTasks ordered;
        std::map<TaskId, OrderedTasks::iterator> index;
    };

    static void insertEntry(Storage& storage, ScheduledTask entry);

    // Constrói um Storage novo; se 'previous' for informado, preserva as
    // prioridades de agendamento das tarefas já conhecidas.
    static Storage buildStorage(const std::vector<Task>& tasks, const Storage* previous);

    template <typename Predicate>
    std::vector<ScheduledTask> collect(Predicate predicate) const;

    // Ponteiro (e não referência) para manter o scheduler movível por atribuição.
    const Repository* repository_;
    Storage storage_;
};

}  // namespace scheduler_service

#endif  // SCHEDULER_SERVICE_HPP