#ifndef TASKCONTROLLER_HPP
#define TASKCONTROLLER_HPP

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>

#include "../model/entities/task/task.hpp"
#include "../model/repository/task_repository.hpp"
#include "../model/services/dependency/dependency_service.hpp"
#include "../model/services/task_index/task_index_service.hpp"
#include "../model/services/task/task_service.hpp"

// Ponte entre a View e o Model: as telas só falam com esta classe, que chama os
// serviços (TaskService, TaskIndexService, DependencyService) e traduz
// exceções do núcleo em mensagens para o usuário.
class TaskController : public QObject
{
    Q_OBJECT

public:
    struct Stats {
        int total = 0;
        int pending = 0;
        int inProgress = 0;
        int completed = 0;
        int overdue = 0;
    };

    // Ordenações da lista (as três primeiras usam árvores AVL; "Execução" usa
    // a ordenação topológica do grafo de dependências).
    enum SortMode { ByPriority = 0, ByDeadline, ByName, ByExecution };
    enum DueFilter { AnyDeadline = 0, DueToday, DueThisWeek };

    explicit TaskController(QObject *parent = nullptr);

    // ------------------------------ Consultas ------------------------------
    // Todas as tarefas, da mais antiga para a mais nova.
    std::vector<task::Task> allTasks() const;
    // Retorna os títulos de tarefas mais frequentes.
    QStringList frequentTaskTitles(int limit = 5) const;
    // Acesso direto por id (tabela hash).
    std::optional<task::Task> task(const QString &id) const;
    Stats stats() const;

    // Lista da tela: busca textual + faixa de prazo (B-Tree) + ordenação.
    std::vector<task::Task> list(const QString &query, SortMode sort, DueFilter due) const;
    // Tarefa sugerida agora (heap de prioridades); vazio se não houver.
    QString nextTaskId() const;
    // Autocompletar (Trie) da última palavra do texto.
    QStringList suggestWords(const QString &prefix) const;
    // "Você quis dizer": correção para a última palavra da busca (Levenshtein).
    QString didYouMean(const QString &query) const;
    // Título de tarefa aberta repetida (ou vazio).
    QString similarTitle(const QString &title, const QString &ignoreId = QString()) const;

    // ---------------------------- Dependências -----------------------------
    // Títulos dos pré-requisitos ainda não concluídos.
    QStringList blockers(const QString &id) const;
    bool isBlocked(const QString &id) const;
    QStringList prerequisiteIds(const QString &id) const;
    // Tarefas abertas que podem ser pré-requisito de `forTaskId` sem criar ciclo.
    std::vector<task::Task> availablePrerequisites(const QString &forTaskId) const;

    // ------------------------------ Comandos -------------------------------
    // Retornam true em caso de sucesso. Em falha, emitem errorOccurred.
    bool createTask(const QString &title, const QString &description,
                    task::Priority priority, const std::optional<QDateTime> &deadline,
                    const QStringList &prerequisites = QStringList());
    bool updateTask(const task::Task &original, const QString &title,
                    const QString &description, task::Priority priority,
                    const std::optional<QDateTime> &deadline,
                    const QStringList &prerequisites);
    bool startTask(const QString &id);
    bool completeTask(const QString &id);
    bool deleteTask(const QString &id);

    // Conversões entre o tempo do núcleo (chrono) e o do Qt.
    static QDateTime toQDateTime(task::Task::TimePoint timePoint);
    static task::Task::TimePoint toTimePoint(const QDateTime &dateTime);

signals:
    void tasksChanged();
    void errorOccurred(const QString &message);

private:
    bool run(const std::function<void()> &action);
    void reindex();
    void ensureNotBlocked(const QString &id) const;
    void setPrerequisites(const task::TaskId &id, const QStringList &wanted);
    std::vector<std::string> executionOrder() const;

    std::shared_ptr<task_repository::ITaskRepository> repository_;
    task_service::TaskService service_;
    dependency_service::DependencyService dependencies_;
    task_index::TaskIndexService index_;
};

#endif // TASKCONTROLLER_HPP
