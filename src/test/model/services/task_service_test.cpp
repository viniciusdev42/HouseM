/*

g++ -std=c++17 -I../../../main task_service_test.cpp 
../../../main/model/services/task/task_service.cpp 
../../../main/model/repository/task_repository.hpp 
../../../main/model/entities/task/task.cpp -o task_service_test

*/

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../../main/model/services/task/task_service.hpp"

// ---------------------------------------------------------------------------
// Mini-harness de testes
// ---------------------------------------------------------------------------
static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::cerr << "  FALHA (" << __FILE__ << ":" << __LINE__ << "): "     \
                      << #cond << "\n";                                          \
        }                                                                        \
    } while (0)

#define CHECK_THROWS(expr, ExType)                                               \
    do {                                                                         \
        ++g_checks;                                                              \
        bool thrown = false;                                                     \
        try { (void)(expr); } catch (const ExType&) { thrown = true; }           \
        catch (...) {}                                                           \
        if (!thrown) {                                                           \
            ++g_failures;                                                        \
            std::cerr << "  FALHA (" << __FILE__ << ":" << __LINE__ << "): "     \
                      << #expr << " deveria lançar " << #ExType << "\n";         \
        }                                                                        \
    } while (0)

static void runTest(const std::string& name, const std::function<void()>& test) {
    const int before = g_failures;
    try {
        test();
    } catch (const std::exception& e) {
        ++g_failures;
        std::cerr << "  EXCEÇÃO inesperada: " << e.what() << "\n";
    }
    std::cout << (g_failures == before ? "[ OK ] " : "[FAIL] ") << name << "\n";
}

// ---------------------------------------------------------------------------
// Dublê de teste: repositório em memória mínimo
// ---------------------------------------------------------------------------
using TS = ::task_service::TaskService;
using TimePoint = TS::TimePoint;

class FakeRepository : public task_repository::ITaskRepository {
public:
    void add(const task::Task& task) override {
        ++saveCount;
        tasks_.insert_or_assign(task.id().value(), task);
    }

    void update(const task::Task& task) override {
        ++saveCount;
        tasks_.insert_or_assign(task.id().value(), task);
    }

    bool remove(const task::TaskId& id) override {
        return tasks_.erase(id.value()) > 0;
    }

    std::optional<task::Task> findById(const task::TaskId& id) const override {
        const auto it = tasks_.find(id.value());
        if (it == tasks_.end()) return std::nullopt;
        return it->second;
    }

    bool existsById(const task::TaskId& id) const override {
        return tasks_.find(id.value()) != tasks_.end();
    }

    std::vector<task::Task> findAll() const override {
        std::vector<task::Task> all;
        all.reserve(tasks_.size());
        for (const auto& entry : tasks_) all.push_back(entry.second);
        return all;
    }

    std::vector<task::Task> findByStatus(task::Status status) const override {
        std::vector<task::Task> result;
        for (const auto& entry : tasks_) {
            if (entry.second.status() == status) result.push_back(entry.second);
        }
        return result;
    }

    std::vector<task::Task> findByPriority(task::Priority priority) const override {
        std::vector<task::Task> result;
        for (const auto& entry : tasks_) {
            if (entry.second.priority() == priority) result.push_back(entry.second);
        }
        return result;
    }

    std::vector<task::Task> findByDeadlineBetween(TimePoint from, TimePoint to) const override {
        std::vector<task::Task> result;
        for (const auto& entry : tasks_) {
            const auto dl = entry.second.deadline();
            if (dl.has_value() && *dl >= from && *dl <= to) {
                result.push_back(entry.second);
            }
        }
        return result;
    }

    std::vector<task::Task> findOverdue(TimePoint now) const override {
        std::vector<task::Task> result;
        for (const auto& entry : tasks_) {
            if (entry.second.isOverdue(now)) {
                result.push_back(entry.second);
            }
        }
        return result;
    }

    std::vector<task::Task> findByCreatedBetween(TimePoint from, TimePoint to) const override {
        std::vector<task::Task> result;
        for (const auto& entry : tasks_) {
            const auto created = entry.second.createdAt();
            if (created >= from && created <= to) {
                result.push_back(entry.second);
            }
        }
        return result;
    }

    std::size_t count() const override {
        return tasks_.size();
    }

    std::size_t countByStatus(task::Status status) const override {
        return findByStatus(status).size();
    }

    int saveCount = 0;

private:
    std::map<std::string, task::Task> tasks_;
};

// Ambiente de teste: repositório falso + relógio controlável + serviço.
struct Env {
    std::shared_ptr<FakeRepository> repo = std::make_shared<FakeRepository>();
    TimePoint now = TimePoint{} + std::chrono::hours(1000);
    TS service;

    Env() : service(repo, [this] { return now; }) {}

    void advance(std::chrono::hours h) { now += h; }

    task::Task create(const std::string& id,
                      task::Priority priority = task::Priority::Medium,
                      std::optional<TimePoint> deadline = std::nullopt) {
        return service.createTask(task::TaskId{id}, "Titulo " + id, "Descricao", priority, deadline);
    }
};

// ---------------------------------------------------------------------------
// Testes
// ---------------------------------------------------------------------------
static void testConstructorRejectsInvalidArguments() {
    CHECK_THROWS(TS(nullptr), std::invalid_argument);
    CHECK_THROWS(TS(std::make_shared<FakeRepository>(), TS::NowProvider{}), std::invalid_argument);
}

static void testCreateTaskPersistsAndReturns() {
    Env env;
    const task::Task task = env.create("t1", task::Priority::High);

    CHECK(task.id() == task::TaskId{"t1"});
    CHECK(task.title() == "Titulo t1");
    CHECK(task.priority() == task::Priority::High);
    CHECK(task.status() == task::Status::Pending);
    CHECK(task.createdAt() == env.now);
    CHECK(env.repo->findById(task::TaskId{"t1"}).has_value());
}

static void testCreateTaskWithInvalidDataDoesNotPersist() {
    Env env;
    const TimePoint past = env.now - std::chrono::hours(1);

    CHECK_THROWS(env.service.createTask(task::TaskId{"a"}, "   ", "d", task::Priority::Low),
                 std::invalid_argument);
    CHECK_THROWS(env.service.createTask(task::TaskId{"b"}, "ok", "d", task::Priority::Low, past),
                 std::invalid_argument);
    CHECK(env.repo->saveCount == 0);
}

static void testStartTask() {
    Env env;
    env.create("t1");
    env.advance(std::chrono::hours(1));

    const task::Task started = env.service.startTask(task::TaskId{"t1"});

    CHECK(started.status() == task::Status::InProgress);
    CHECK(started.updatedAt() == env.now);
    CHECK(env.service.getTaskById(task::TaskId{"t1"})->status() == task::Status::InProgress);
    // Só tarefas pendentes podem ser iniciadas.
    CHECK_THROWS(env.service.startTask(task::TaskId{"t1"}), std::logic_error);
}

static void testCompleteTask() {
    Env env;
    env.create("t1");

    // Regra atual: so uma tarefa EM ANDAMENTO pode ser concluida.
    CHECK_THROWS(env.service.completeTask(task::TaskId{"t1"}), std::logic_error);

    env.service.startTask(task::TaskId{"t1"});
    env.advance(std::chrono::hours(2));

    const task::Task done = env.service.completeTask(task::TaskId{"t1"});

    CHECK(done.isCompleted());
    CHECK(done.completedAt().has_value() && *done.completedAt() == env.now);
    CHECK(env.service.getTaskById(task::TaskId{"t1"})->isCompleted());
    CHECK_THROWS(env.service.completeTask(task::TaskId{"t1"}), std::logic_error);
}

static void testOperationsOnMissingTaskThrowNotFound() {
    Env env;
    const task::TaskId missing{"nao-existe"};

    CHECK_THROWS(env.service.startTask(missing), task_service::TaskNotFoundException);
    CHECK_THROWS(env.service.completeTask(missing), task_service::TaskNotFoundException);
    CHECK_THROWS(env.service.updateTaskTitle(missing, "x"), task_service::TaskNotFoundException);
    CHECK_THROWS(env.service.updateTaskDescription(missing, "x"), task_service::TaskNotFoundException);
    CHECK_THROWS(env.service.updateTaskPriority(missing, task::Priority::Low),
                 task_service::TaskNotFoundException);
    CHECK_THROWS(env.service.deleteTask(missing), task_service::TaskNotFoundException);
    CHECK_THROWS(env.service.updateTaskDeadline(missing, std::nullopt),
                 task_service::TaskNotFoundException);
}

static void testUpdateTaskFields() {
    Env env;
    env.create("t1");
    const task::TaskId id{"t1"};
    env.advance(std::chrono::hours(1));

    CHECK(env.service.updateTaskTitle(id, "Novo titulo").title() == "Novo titulo");
    CHECK(env.service.updateTaskDescription(id, "Nova desc").description() == "Nova desc");
    CHECK(env.service.updateTaskPriority(id, task::Priority::Critical).priority() ==
          task::Priority::Critical);

    const TimePoint deadline = env.now + std::chrono::hours(5);
    const task::Task updated = env.service.updateTaskDeadline(id, deadline);
    CHECK(updated.deadline().has_value() && *updated.deadline() == deadline);
    CHECK(updated.updatedAt() == env.now);

    // Tudo foi persistido.
    const auto stored = env.service.getTaskById(id);
    CHECK(stored.has_value());
    CHECK(stored->title() == "Novo titulo");
    CHECK(stored->priority() == task::Priority::Critical);
}

static void testUpdateWithInvalidDataOrCompletedTaskThrows() {
    Env env;
    env.create("t1");
    const task::TaskId id{"t1"};

    CHECK_THROWS(env.service.updateTaskTitle(id, ""), std::invalid_argument);
    CHECK_THROWS(env.service.updateTaskDeadline(id, env.now - std::chrono::hours(1)),
                 std::invalid_argument);

    env.service.startTask(id);
    env.service.completeTask(id);
    CHECK_THROWS(env.service.updateTaskTitle(id, "x"), std::logic_error);
    CHECK_THROWS(env.service.updateTaskPriority(id, task::Priority::Low), std::logic_error);
}

static void testDeleteTask() {
    Env env;
    env.create("t1");
    env.create("t2");

    env.service.deleteTask(task::TaskId{"t1"});

    CHECK(!env.service.getTaskById(task::TaskId{"t1"}).has_value());
    CHECK(env.service.getTaskById(task::TaskId{"t2"}).has_value());  // so a t1 sai
    CHECK(env.service.listAllTasks().size() == 1);

    // Excluir de novo a mesma tarefa: ela nao existe mais.
    CHECK_THROWS(env.service.deleteTask(task::TaskId{"t1"}), task_service::TaskNotFoundException);
}

static void testGetTaskById() {
    Env env;
    env.create("t1");

    CHECK(env.service.getTaskById(task::TaskId{"t1"}).has_value());
    CHECK(!env.service.getTaskById(task::TaskId{"outra"}).has_value());
}

static void testListAllTasks() {
    Env env;
    CHECK(env.service.listAllTasks().empty());

    env.create("t1");
    env.create("t2");
    CHECK(env.service.listAllTasks().size() == 2);
}

static void testListPendingAndCompletedTasks() {
    Env env;
    env.create("pendente");
    env.create("em-andamento");
    env.create("concluida");
    env.service.startTask(task::TaskId{"em-andamento"});
    env.service.startTask(task::TaskId{"concluida"});
    env.service.completeTask(task::TaskId{"concluida"});

    const auto pending = env.service.listPendingTasks();
    CHECK(pending.size() == 1);
    CHECK(pending.size() == 1 && pending[0].id() == task::TaskId{"pendente"});

    const auto completed = env.service.listCompletedTasks();
    CHECK(completed.size() == 1);
    CHECK(completed.size() == 1 && completed[0].id() == task::TaskId{"concluida"});
}

static void testListOverdueTasks() {
    Env env;
    const TimePoint deadline = env.now + std::chrono::hours(1);

    env.create("vencida", task::Priority::Medium, deadline);
    env.create("concluida", task::Priority::Medium, deadline);
    env.create("sem-prazo");
    env.create("no-prazo", task::Priority::Medium, env.now + std::chrono::hours(10));
    env.service.startTask(task::TaskId{"concluida"});
    env.service.completeTask(task::TaskId{"concluida"});

    CHECK(env.service.listOverdueTasks().empty());  // ainda dentro do prazo

    env.advance(std::chrono::hours(2));  // passa o prazo de "vencida"

    const auto overdue = env.service.listOverdueTasks();
    CHECK(overdue.size() == 1);
    CHECK(overdue.size() == 1 && overdue[0].id() == task::TaskId{"vencida"});
}

// ---------------------------------------------------------------------------
int main() {
    runTest("construtor rejeita argumentos invalidos", testConstructorRejectsInvalidArguments);
    runTest("createTask persiste e retorna a tarefa", testCreateTaskPersistsAndReturns);
    runTest("createTask com dados invalidos nao persiste", testCreateTaskWithInvalidDataDoesNotPersist);
    runTest("startTask", testStartTask);
    runTest("completeTask", testCompleteTask);
    runTest("operacoes em tarefa inexistente lancam TaskNotFoundException",
            testOperationsOnMissingTaskThrowNotFound);
    runTest("updateTask* atualizam e persistem", testUpdateTaskFields);
    runTest("updateTask* com dados invalidos ou tarefa concluida lancam",
            testUpdateWithInvalidDataOrCompletedTaskThrows);
    runTest("deleteTask remove e lanca se inexistente", testDeleteTask);
    runTest("getTaskById", testGetTaskById);
    runTest("listAllTasks", testListAllTasks);
    runTest("listPendingTasks / listCompletedTasks", testListPendingAndCompletedTasks);
    runTest("listOverdueTasks", testListOverdueTasks);

    std::cout << "\n" << g_checks << " verificacoes, " << g_failures << " falha(s)\n";
    return g_failures == 0 ? 0 : 1;
}