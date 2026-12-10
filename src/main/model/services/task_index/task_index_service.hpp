#ifndef TASK_INDEX_SERVICE
#define TASK_INDEX_SERVICE

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "../../entities/task/task.hpp"
#include "../../structures/avl/avl.hpp"
#include "../../structures/b_tree/b_tree.hpp"
#include "../../structures/digital_search/digital_search.hpp"
#include "../../structures/hash_table/hash_table.hpp"
#include "../../structures/priority_list/priority_list.hpp"
#include "../../structures/trie/trie.hpp"

namespace task_index {

enum class SortMode { Priority, Deadline, Name };

// ---------------------------------------------------------------------------
// TaskIndexService: índices em memória que a interface consulta.
//
// Cada estrutura de dados resolve uma necessidade concreta do app:
//   HashTable ........ acesso direto à tarefa pelo id
//   AVL (3 árvores) .. lista ordenada por prioridade, prazo ou nome
//   PriorityList ..... "próxima tarefa" sugerida (heap de máxima)
//   B-Tree ........... consulta por faixa de prazo (hoje, próximos 7 dias)
//   Trie ............. autocompletar da busca
//   Normalizer/Tokenizer + KMP/Boyer-Moore ... busca textual sem acento/caixa
//   Levenshtein ...... "você quis dizer" e títulos parecidos
//   Rabin-Karp ....... títulos que contêm um ao outro
//   Digital Search Tree ... teste rápido de título repetido (hash de 32 bits)
//
// O serviço guarda um retrato (snapshot) das tarefas; rebuild() o refaz.
// ---------------------------------------------------------------------------
class TaskIndexService {
public:
    using TimePoint = task::Task::TimePoint;

    // Refaz todos os índices. `blockedIds` são as tarefas que esperam outra
    // (dependência) e por isso não podem ser a "próxima".
    void rebuild(const std::vector<task::Task>& tasks,
                 const std::unordered_set<std::string>& blockedIds = {},
                 TimePoint now = task::Task::Clock::now());

    // Hash Table
    const task::Task* findById(const std::string& id) const;

    // Heap: tarefa aberta mais importante (prioridade e depois prazo).
    std::optional<std::string> nextTaskId() const;

    // AVL: ids em ordem (abertas antes das concluídas).
    std::vector<std::string> orderedIds(SortMode mode) const;

    // B-Tree: ids de tarefas abertas com prazo em [from, to), por prazo.
    std::vector<std::string> dueBetween(TimePoint from, TimePoint to) const;

    // Texto: ids das tarefas cujo título/descrição contêm TODAS as palavras
    // da busca (ignora acentos e maiúsculas).
    std::vector<std::string> search(const std::string& query) const;

    // Trie: palavras que começam com o prefixo.
    std::vector<std::string> suggestWords(const std::string& prefix,
                                          std::size_t maxResults = 6) const;

    // Levenshtein: palavra conhecida mais parecida com a última palavra da busca.
    std::optional<std::string> didYouMean(const std::string& query) const;

    // Título de uma tarefa aberta parecida com `title` (igual, contida ou com
    // erro de digitação). `ignoreId` evita comparar a tarefa com ela mesma.
    std::optional<std::string> findSimilarTitle(const std::string& title,
                                                const std::string& ignoreId = {}) const;

    // Minúsculas e sem acentos.
    static std::string normalize(const std::string& text);

    std::size_t size() const noexcept { return tasks_.size(); }

private:
    std::vector<std::string> idsFromKeys(const std::vector<std::string>& keys) const;

    std::vector<task::Task> tasks_;
    std::vector<std::string> searchText_;  // título + descrição normalizados
    std::vector<std::string> normTitles_;

    HashTable byId_;
    PriorityList next_;
    AVLTree<std::string> byPriority_;
    AVLTree<std::string> byDeadline_;
    AVLTree<std::string> byName_;
    BTree dueTree_{3};
    HashTable dueSlots_;
    Trie words_;
    digital_search::DigitalSearchTree<std::uint32_t> titleHashes_;
};

}  // namespace task_index

#endif  // TASK_INDEX_SERVICE
