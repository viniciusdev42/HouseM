#include "task_controller.hpp"

#include <QUuid>
#include <chrono>
#include <ctime>
#include <exception>
#include <algorithm>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <unordered_map>

#include <QDate>

namespace {

using Clock = task::Task::Clock;

// Traduz as mensagens (em inglês) lançadas pelo núcleo.
QString translate(const std::exception &error)
{
    const std::string message = error.what();
    auto has = [&message](const char *text) {
        return message.find(text) != std::string::npos;
    };

    if (message.rfind("blocked:", 0) == 0) {
        return QStringLiteral("Antes é preciso concluir: %1.")
            .arg(QString::fromStdString(message.substr(8)).trimmed());
    }
    if (has("would create a cycle"))
        return QStringLiteral("Essas dependências formariam um ciclo (uma tarefa esperaria por ela mesma).");
    if (has("title must not be empty"))
        return QStringLiteral("O título não pode ficar vazio.");
    if (has("deadline must not be in the past"))
        return QStringLiteral("O prazo não pode estar no passado.");
    if (has("only a pending task can be started"))
        return QStringLiteral("Só uma tarefa pendente pode ser iniciada.");
    if (has("already completed"))
        return QStringLiteral("Essa tarefa já está concluída.");
    if (has("completed task"))
        return QStringLiteral("Tarefas concluídas não podem ser editadas.");
    if (has("not found"))
        return QStringLiteral("Tarefa não encontrada.");
    if (has("invalid format"))
        return QStringLiteral("Identificador de tarefa inválido.");
    return QString::fromUtf8(message.c_str());
}

qint64 seconds(task::Task::TimePoint timePoint)
{
    return static_cast<qint64>(Clock::to_time_t(timePoint));
}

} // namespace

TaskController::TaskController(QObject *parent)
    : QObject(parent),
      repository_(std::make_shared<task_repository::InMemoryTaskRepository>()),
      service_(repository_),
      dependencies_(*repository_)
{
    reindex();
}

// ------------------------------- Consultas ---------------------------------

std::vector<task::Task> TaskController::allTasks() const
{
    return service_.listAllTasks();
}
QStringList TaskController::frequentTaskTitles(int limit) const
{
    struct Frequency {
        QString title;
        int count = 0;
        int lastIndex = 0;
    };

    const std::vector<task::Task> tasks = allTasks();

    std::unordered_map<std::string, size_t> positions;
    std::vector<Frequency> frequencies;

    for (int i = 0; i < static_cast<int>(tasks.size()); ++i) {
        QString title = QString::fromStdString(tasks[i].title()).trimmed();

        if (title.isEmpty())
            continue;

        const std::string key = title.toCaseFolded().toStdString();

        auto it = positions.find(key);

        if (it == positions.end()) {
            positions[key] = frequencies.size();

            frequencies.push_back({
                title,
                1,
                i
            });
        } else {
            Frequency &frequency = frequencies[it->second];
            frequency.count++;
            frequency.lastIndex = i;
        }
    }

    std::sort(
        frequencies.begin(),
        frequencies.end(),
        [](const Frequency &a, const Frequency &b) {
            if (a.count != b.count)
                return a.count > b.count;

            return a.lastIndex > b.lastIndex;
        }
    );

    QStringList result;

    for (int i = 0;
         i < static_cast<int>(frequencies.size()) && i < limit;
         ++i) {
        result << frequencies[i].title;
    }

    return result;
}

std::optional<task::Task> TaskController::task(const QString &id) const
{
    if (const task::Task *found = index_.findById(id.toStdString()))
        return *found;
    return std::nullopt;
}

TaskController::Stats TaskController::stats() const
{
    Stats result;
    const auto now = Clock::now();
    for (const task::Task &task : service_.listAllTasks()) {
        ++result.total;
        switch (task.status()) {
        case task::Status::Pending:    ++result.pending; break;
        case task::Status::InProgress: ++result.inProgress; break;
        case task::Status::Completed:  ++result.completed; break;
        }
        if (task.isOverdue(now))
            ++result.overdue;
    }
    return result;
}

std::vector<std::string> TaskController::executionOrder() const
{
    const std::vector<std::string> base = index_.orderedIds(task_index::SortMode::Priority);

    // Ordem topológica do grafo: pré-requisitos antes de quem depende deles.
    std::vector<std::string> result;
    std::unordered_set<std::string> placed;
    for (const task::Task &item : dependencies_.getTopologicalOrder()) {
        const task::Task *found = index_.findById(item.id().value());
        if (found && !found->isCompleted()) {
            result.push_back(item.id().value());
            placed.insert(item.id().value());
        }
    }
    for (const std::string &id : base) {
        if (placed.count(id) == 0)
            result.push_back(id);
    }
    return result;
}

std::vector<task::Task> TaskController::list(const QString &query, SortMode sort,
                                             DueFilter due) const
{
    std::vector<std::string> ids;
    switch (sort) {
    case ByDeadline:  ids = index_.orderedIds(task_index::SortMode::Deadline); break;
    case ByName:      ids = index_.orderedIds(task_index::SortMode::Name); break;
    case ByExecution: ids = executionOrder(); break;
    case ByPriority:
    default:          ids = index_.orderedIds(task_index::SortMode::Priority); break;
    }

    // Conjunto de ids permitidos pelos filtros de busca e de prazo.
    bool filtering = false;
    std::unordered_set<std::string> allowed;
    auto restrictTo = [&](const std::vector<std::string> &matches) {
        std::unordered_set<std::string> incoming(matches.begin(), matches.end());
        if (!filtering) {
            allowed = std::move(incoming);
            filtering = true;
            return;
        }
        for (auto it = allowed.begin(); it != allowed.end();) {
            it = incoming.count(*it) ? std::next(it) : allowed.erase(it);
        }
    };

    if (!query.trimmed().isEmpty())
        restrictTo(index_.search(query.toStdString()));

    if (due != AnyDeadline) {
        const QDateTime start = QDate::currentDate().startOfDay();
        const QDateTime end = start.addDays(due == DueToday ? 1 : 7);
        restrictTo(index_.dueBetween(toTimePoint(start), toTimePoint(end)));
    }

    std::vector<task::Task> result;
    for (const std::string &id : ids) {
        if (filtering && allowed.count(id) == 0)
            continue;
        if (const task::Task *found = index_.findById(id))
            result.push_back(*found);
    }
    return result;
}

QString TaskController::nextTaskId() const
{
    const std::optional<std::string> id = index_.nextTaskId();
    return id ? QString::fromStdString(*id) : QString();
}

QStringList TaskController::suggestWords(const QString &prefix) const
{
    QStringList result;
    for (const std::string &word : index_.suggestWords(prefix.toStdString()))
        result << QString::fromStdString(word);
    return result;
}

QString TaskController::didYouMean(const QString &query) const
{
    const std::optional<std::string> guess = index_.didYouMean(query.toStdString());
    return guess ? QString::fromStdString(*guess) : QString();
}

QString TaskController::similarTitle(const QString &title, const QString &ignoreId) const
{
    const std::optional<std::string> similar =
        index_.findSimilarTitle(title.toStdString(), ignoreId.toStdString());
    return similar ? QString::fromStdString(*similar) : QString();
}

// ------------------------------- Dependências ------------------------------

QStringList TaskController::blockers(const QString &id) const
{
    QStringList titles;
    try {
        for (const dependency::Dependency &dependency :
             dependencies_.getDependencies(task::TaskId(id.toStdString()))) {
            const task::Task *prerequisite = index_.findById(dependency.prerequisiteId().value());
            if (prerequisite && !prerequisite->isCompleted())
                titles << QString::fromStdString(prerequisite->title());
        }
    } catch (const std::exception &) {
    }
    return titles;
}

bool TaskController::isBlocked(const QString &id) const
{
    return !blockers(id).isEmpty();
}

QStringList TaskController::prerequisiteIds(const QString &id) const
{
    QStringList ids;
    try {
        for (const dependency::Dependency &dependency :
             dependencies_.getDependencies(task::TaskId(id.toStdString()))) {
            ids << QString::fromStdString(dependency.prerequisiteId().value());
        }
    } catch (const std::exception &) {
    }
    return ids;
}

std::vector<task::Task> TaskController::availablePrerequisites(const QString &forTaskId) const
{
    std::vector<task::Task> result;
    std::optional<task::TaskId> self;
    try {
        if (!forTaskId.isEmpty())
            self = task::TaskId(forTaskId.toStdString());
    } catch (const std::exception &) {
    }

    for (const task::Task &candidate : service_.listAllTasks()) {
        if (candidate.isCompleted())
            continue;
        if (self && (candidate.id() == *self
                     || dependencies_.detectCycle(candidate.id(), *self))) {
            continue;
        }
        result.push_back(candidate);
    }
    return result;
}

void TaskController::ensureNotBlocked(const QString &id) const
{
    const QStringList waiting = blockers(id);
    if (!waiting.isEmpty())
        throw std::runtime_error("blocked: " + waiting.join(QStringLiteral(", ")).toStdString());
}

void TaskController::setPrerequisites(const task::TaskId &id, const QStringList &wanted)
{
    std::set<task::TaskId> target;
    for (const QString &text : wanted)
        target.insert(task::TaskId(text.toStdString()));

    std::set<task::TaskId> current;
    for (const dependency::Dependency &dependency : dependencies_.getDependencies(id))
        current.insert(dependency.prerequisiteId());

    // Valida tudo antes de alterar o grafo.
    for (const task::TaskId &prerequisite : target) {
        if (current.count(prerequisite) == 0 && dependencies_.detectCycle(prerequisite, id))
            throw std::logic_error("dependency would create a cycle");
    }
    for (const task::TaskId &prerequisite : current) {
        if (target.count(prerequisite) == 0)
            dependencies_.removeDependency(prerequisite, id);
    }
    for (const task::TaskId &prerequisite : target) {
        if (current.count(prerequisite) == 0)
            dependencies_.addDependency(prerequisite, id);
    }
}

// -------------------------------- Comandos ---------------------------------

bool TaskController::createTask(const QString &title, const QString &description,
                                task::Priority priority,
                                const std::optional<QDateTime> &deadline,
                                const QStringList &prerequisites)
{
    return run([&] {
        std::optional<task::Task::TimePoint> limit;
        if (deadline)
            limit = toTimePoint(*deadline);
        const task::Task created = service_.createTask(
            task::TaskId(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()),
            title.trimmed().toStdString(), description.toStdString(), priority, limit);
        if (!prerequisites.isEmpty())
            setPrerequisites(created.id(), prerequisites);
    });
}

bool TaskController::updateTask(const task::Task &original, const QString &title,
                                const QString &description, task::Priority priority,
                                const std::optional<QDateTime> &deadline,
                                const QStringList &prerequisites)
{
    return run([&] {
        const task::TaskId &id = original.id();

        // Só envia o que mudou: reenviar um prazo que já passou seria recusado.
        // O prazo vai primeiro por ser a validação que mais costuma falhar.
        const auto &oldDeadline = original.deadline();
        const bool deadlineChanged =
            oldDeadline.has_value() != deadline.has_value()
            || (oldDeadline && deadline
                && seconds(*oldDeadline) != deadline->toSecsSinceEpoch());
        if (deadlineChanged) {
            std::optional<task::Task::TimePoint> limit;
            if (deadline)
                limit = toTimePoint(*deadline);
            service_.updateTaskDeadline(id, limit);
        }

        const std::string newTitle = title.trimmed().toStdString();
        if (newTitle != original.title())
            service_.updateTaskTitle(id, newTitle);

        const std::string newDescription = description.toStdString();
        if (newDescription != original.description())
            service_.updateTaskDescription(id, newDescription);

        if (priority != original.priority())
            service_.updateTaskPriority(id, priority);

        setPrerequisites(id, prerequisites);
    });
}

bool TaskController::startTask(const QString &id)
{
    return run([&] {
        ensureNotBlocked(id);
        service_.startTask(task::TaskId(id.toStdString()));
    });
}

bool TaskController::completeTask(const QString &id)
{
    return run([&] {
        ensureNotBlocked(id);
        service_.completeTask(task::TaskId(id.toStdString()));
    });
}

bool TaskController::deleteTask(const QString &id)
{
    return run([&] {
        const task::TaskId taskId = task::TaskId(id.toStdString());
        service_.deleteTask(taskId);
        dependencies_.removeTaskDependencies(taskId);
    });
}

// ------------------------------- Conversões --------------------------------

QDateTime TaskController::toQDateTime(task::Task::TimePoint timePoint)
{
    return QDateTime::fromSecsSinceEpoch(seconds(timePoint));
}

task::Task::TimePoint TaskController::toTimePoint(const QDateTime &dateTime)
{
    return Clock::from_time_t(static_cast<std::time_t>(dateTime.toSecsSinceEpoch()));
}

// -------------------------------- Privados ---------------------------------

bool TaskController::run(const std::function<void()> &action)
{
    try {
        action();
    } catch (const std::exception &error) {
        reindex();  // uma operação pode ter alterado parte do estado antes de falhar
        emit errorOccurred(translate(error));
        return false;
    }
    reindex();
    emit tasksChanged();
    return true;
}

// Refaz os índices (AVL, hash, heap, B-Tree, Trie...) a partir do estado atual.
void TaskController::reindex()
{
    const std::vector<task::Task> tasks = service_.listAllTasks();

    std::set<task::TaskId> completed;
    for (const task::Task &task : tasks) {
        if (task.isCompleted())
            completed.insert(task.id());
    }

    std::unordered_set<std::string> blocked;
    for (const task::Task &item : dependencies_.getBlockedTasks(completed))
        blocked.insert(item.id().value());

    index_.rebuild(tasks, blocked);
}