/*
  Compile com g++ -std=c++17 -Wall -Wextra -Wpedantic \
  -I../../../main \
  project_test.cpp \
  ../../../main/model/entities/project/project.cpp \
  ../../../main/model/entities/task/task.cpp \
  -o project_test && ./project_test
*/

#include <chrono>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../../main/model/entities/project/project.hpp"

using ::project::Clock;
using ::project::Project;
using ::project::ProjectStatus;
using ::project::TaskId;
using ::project::TimePoint;
using ::project::toString;
using std::chrono::hours;

namespace {

int g_total = 0;
int g_failed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_total;                                                               \
        if (!(cond)) {                                                           \
            ++g_failed;                                                          \
            std::cerr << "  FALHOU (linha " << __LINE__ << "): " #cond "\n";     \
        }                                                                        \
    } while (0)

#define CHECK_THROWS(ExceptionType, expr)                                        \
    do {                                                                         \
        ++g_total;                                                               \
        bool thrown = false;                                                     \
        try {                                                                    \
            expr;                                                                \
        } catch (const ExceptionType&) {                                         \
            thrown = true;                                                       \
        } catch (...) {                                                          \
        }                                                                        \
        if (!thrown) {                                                           \
            ++g_failed;                                                          \
            std::cerr << "  FALHOU (linha " << __LINE__ << "): esperava "        \
                      << #ExceptionType << " em: " #expr "\n";                   \
        }                                                                        \
    } while (0)

// AJUSTE AQUI se ::task::TaskId tiver outro construtor (ex.: uint64_t ou outro tipo).
TaskId makeTask(const std::string& value) { return TaskId(value); }

Project makeProject(TimePoint createdAt = Clock::now()) {
    return Project(1, "Meu Projeto", "Descricao", std::nullopt, createdAt);
}

void run(const char* name, void (*test)()) {
    std::cout << "[teste] " << name << "\n";
    test();
}

// --- toString ---

void testToString() {
    CHECK(toString(ProjectStatus::Active) == "Active");
    CHECK(toString(ProjectStatus::Completed) == "Completed");
    CHECK(toString(ProjectStatus::Archived) == "Archived");
    CHECK(toString(static_cast<ProjectStatus>(255)) == "Unknown");
}

// --- Construtor ---

void testConstructorValid() {
    const auto now = Clock::now();
    Project p(7, "  Nome  ", "desc", now + hours(1), now);
    CHECK(p.id() == 7);
    CHECK(p.name() == "Nome");
    CHECK(p.description() == "desc");
    CHECK(p.status() == ProjectStatus::Active);
    CHECK(p.isActive());
    CHECK(p.taskIds().empty());
    CHECK(p.taskCount() == 0);
    CHECK(p.createdAt() == now);
    CHECK(p.updatedAt() == now);
    CHECK(p.deadline() == now + hours(1));
}

void testConstructorInvalid() {
    const auto now = Clock::now();
    CHECK_THROWS(std::invalid_argument, Project(Project::kInvalidId, "X", {}, std::nullopt, now));
    CHECK_THROWS(std::invalid_argument, Project(1, "   ", {}, std::nullopt, now));
    CHECK_THROWS(std::invalid_argument,
                 Project(1, std::string(Project::kMaxNameLength + 1, 'a'), {}, std::nullopt, now));
    CHECK_THROWS(std::invalid_argument,
                 Project(1, "X", std::string(Project::kMaxDescriptionLength + 1, 'a'),
                         std::nullopt, now));
    CHECK_THROWS(std::invalid_argument, Project(1, "X", {}, now - hours(1), now));
}

// --- restore ---

void testRestore() {
    const auto created = Clock::now();
    const auto updated = created + hours(2);
    const auto tA = makeTask("a");
    const auto tB = makeTask("b");

    auto p = Project::restore(3, "Nome", "desc", ProjectStatus::Completed, std::nullopt,
                              created, updated, {tA, tB});
    CHECK(p.status() == ProjectStatus::Completed);
    CHECK(p.isCompleted());
    CHECK(p.createdAt() == created);
    CHECK(p.updatedAt() == updated);
    CHECK(p.taskCount() == 2);
    CHECK(p.taskIds().size() == 2);
    CHECK(p.hasTask(tA));
    CHECK(p.hasTask(tB));

    CHECK_THROWS(std::invalid_argument,
                 Project::restore(3, "Nome", "", ProjectStatus::Active, std::nullopt,
                                  created, created - hours(1), {}));
    CHECK_THROWS(std::invalid_argument,
                 Project::restore(3, "Nome", "", ProjectStatus::Active, std::nullopt,
                                  created, created, {tA, tA}));
}

// --- Consultas ---

void testIsOverdue() {
    const auto now = Clock::now();
    Project p(1, "X", {}, now + hours(1), now);
    CHECK(!p.isOverdue(now));
    CHECK(p.isOverdue(now + hours(2)));

    p.complete(now);
    CHECK(!p.isOverdue(now + hours(2)));

    Project semPrazo = makeProject(now);
    CHECK(!semPrazo.isOverdue(now + hours(100)));
}

// --- Metadados ---

void testMetadata() {
    const auto t0 = Clock::now();
    Project p = makeProject(t0);

    // clearDeadline sem prazo não deve alterar updatedAt_
    p.clearDeadline(t0 + hours(10));
    CHECK(p.updatedAt() == t0);

    p.rename("  Novo  ", t0 + hours(1));
    CHECK(p.name() == "Novo");
    CHECK(p.updatedAt() == t0 + hours(1));
    CHECK_THROWS(std::invalid_argument, p.rename("   ", t0 + hours(2)));

    p.setDescription("outra", t0 + hours(2));
    CHECK(p.description() == "outra");
    CHECK_THROWS(std::invalid_argument,
                 p.setDescription(std::string(Project::kMaxDescriptionLength + 1, 'a'),
                                  t0 + hours(3)));

    // Prazo é validado contra createdAt_ (t0)
    p.setDeadline(t0 + hours(5), t0 + hours(3));
    CHECK(p.deadline() == t0 + hours(5));
    CHECK(p.updatedAt() == t0 + hours(3));
    CHECK_THROWS(std::invalid_argument, p.setDeadline(t0 - hours(1), t0 + hours(4)));

    p.clearDeadline(t0 + hours(4));
    CHECK(!p.deadline().has_value());
    CHECK(p.updatedAt() == t0 + hours(4));

    // Projeto Completed ainda permite editar metadados
    p.complete(t0 + hours(5));
    p.rename("Concluido Atualizado", t0 + hours(6));
    CHECK(p.name() == "Concluido Atualizado");
    CHECK(p.updatedAt() == t0 + hours(6));
}

void testTouchNeverGoesBackwards() {
    const auto t0 = Clock::now();
    Project p = makeProject(t0);
    p.rename("Novo", t0 + hours(5));
    p.rename("Outro", t0 + hours(1));
    CHECK(p.updatedAt() == t0 + hours(5));
}

// --- Tarefas ---

void testTasks() {
    const auto t0 = Clock::now();
    Project p = makeProject(t0);
    const auto t1 = makeTask("t1");
    const auto t2 = makeTask("t2");
    const auto t3 = makeTask("t3");
    const auto missing = makeTask("inexistente");

    CHECK_THROWS(std::invalid_argument, p.addTask(makeTask("   "), t0 + hours(1)));

    CHECK(p.addTask(t1, t0 + hours(1)));
    CHECK(p.hasTask(t1));
    CHECK(p.taskCount() == 1);
    CHECK(p.updatedAt() == t0 + hours(1));
    CHECK(!p.addTask(t1, t0 + hours(2)));
    CHECK(p.taskCount() == 1);

    CHECK(!p.removeTask(missing, t0 + hours(3)));
    CHECK(p.removeTask(t1, t0 + hours(3)));
    CHECK(!p.hasTask(t1));
    CHECK(p.taskCount() == 0);
    CHECK(p.updatedAt() == t0 + hours(3));

    (void)t2;
    (void)t3;
}

void testTasksRestrictedByStatus() {
    Project p = makeProject();
    const auto t1 = makeTask("t1");
    const auto t2 = makeTask("t2");
    const auto t3 = makeTask("t3");

    p.addTask(t1);
    p.complete();
    CHECK_THROWS(std::logic_error, p.addTask(t2));
    CHECK(p.removeTask(t1));

    p.archive();
    CHECK(p.isArchived());
    CHECK_THROWS(std::logic_error, p.addTask(t3));
    CHECK_THROWS(std::logic_error, p.removeTask(t3));
}

// --- Transições ---

void testTransitions() {
    Project p = makeProject();

    CHECK_THROWS(std::logic_error, p.reopen());
    CHECK_THROWS(std::logic_error, p.unarchive());

    p.complete();
    CHECK(p.isCompleted());
    CHECK_THROWS(std::logic_error, p.complete());

    p.reopen();
    CHECK(p.isActive());

    p.archive();
    CHECK(p.isArchived());
    CHECK_THROWS(std::logic_error, p.archive());
    CHECK_THROWS(std::logic_error, p.complete());
    CHECK_THROWS(std::logic_error, p.reopen());

    p.unarchive();
    CHECK(p.isActive());
}

void testArchivedBlocksMetadataEdits() {
    Project p = makeProject();
    p.archive();
    CHECK_THROWS(std::logic_error, p.rename("Novo"));
    CHECK_THROWS(std::logic_error, p.setDescription("x"));
    CHECK_THROWS(std::logic_error, p.setDeadline(Clock::now() + hours(1)));
    CHECK_THROWS(std::logic_error, p.clearDeadline());
}

// --- Igualdade ---

void testEquality() {
    Project a(1, "A");
    Project b(1, "B");
    Project c(2, "A");
    CHECK(a == b);
    CHECK(a != c);
}

}  // namespace

int main() {
    run("toString", testToString);
    run("construtor valido", testConstructorValid);
    run("construtor invalido", testConstructorInvalid);
    run("restore", testRestore);
    run("isOverdue", testIsOverdue);
    run("metadados", testMetadata);
    run("touch nao retrocede", testTouchNeverGoesBackwards);
    run("tarefas", testTasks);
    run("tarefas x status", testTasksRestrictedByStatus);
    run("transicoes", testTransitions);
    run("arquivado bloqueia edicoes", testArchivedBlocksMetadataEdits);
    run("igualdade", testEquality);

    std::cout << "\n" << (g_total - g_failed) << "/" << g_total << " verificacoes passaram.\n";
    return g_failed == 0 ? 0 : 1;
}