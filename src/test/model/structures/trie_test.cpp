/*
  
  g++ -std=c++17 -Wall -Wextra -I../../../main trie_test.cpp ../../../main/model/structures/trie/trie.cpp 
  ../../../main/model/entities/task/task.cpp -o trie_test

*/

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../../../main/model/structures/trie/trie.hpp"

namespace {

int g_checks = 0;
int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            std::cerr << "  FALHOU (linha " << __LINE__ << "): " #cond "\n"; \
        }                                                                    \
    } while (0)

using TaskId = ::task::TaskId;
using Words = std::vector<std::string>;
using Ids = std::vector<TaskId>;

TaskId makeTaskId(int n) {
    return TaskId{std::to_string(n)};
}

bool containsWord(const Words& words, const std::string& w) {
    return std::find(words.begin(), words.end(), w) != words.end();
}

bool sameWordsUnordered(Words a, Words b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

bool sameIdsUnordered(Ids a, Ids b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}

// ---------------------------------------------------------------- testes

void testInsertSearchFind() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);
    const TaskId id3 = makeTaskId(3);

    CHECK(TaskId::kInvalidId.value().empty());
    CHECK(!TaskId::kInvalidId.isValid());
    CHECK(id1.isValid());

    CHECK(t.insert("casa", id1));
    CHECK(!t.insert("casa", id1));  // associação repetida
    CHECK(t.insert("casa", id2));   // mesma palavra, outra tarefa

    CHECK(t.search("casa"));
    CHECK(!t.search("cas"));      // prefixo não é palavra
    CHECK(!t.search("casas"));
    CHECK(!t.search(""));

    CHECK(sameIdsUnordered(t.findTaskIds("casa"), Ids{id1, id2}));
    CHECK(t.findTaskIds("outra").empty());
    CHECK(t.findTaskIds("").empty());

    CHECK(t.size() == 1);  // palavras distintas, não associações

    // Palavra vazia lança exceção e não altera a Trie.
    bool threwEmptyWord = false;
    try {
        t.insert("", id3);
    } catch (const std::invalid_argument&) {
        threwEmptyWord = true;
    }
    CHECK(threwEmptyWord);
    CHECK(!t.search(""));
    CHECK(t.size() == 1);

    // TaskId::kInvalidId lança exceção e não altera a Trie.
    bool threwInvalidId = false;
    try {
        t.insert("porta", TaskId::kInvalidId);
    } catch (const std::invalid_argument&) {
        threwInvalidId = true;
    }
    CHECK(threwInvalidId);
    CHECK(!t.search("porta"));
    CHECK(t.size() == 1);
}

void testStartsWith() {
    Trie t;
    const TaskId id1 = makeTaskId(1);

    CHECK(!t.startsWith(""));  // Trie vazia
    t.insert("casa", id1);

    CHECK(t.startsWith(""));
    CHECK(t.startsWith("ca"));
    CHECK(t.startsWith("casa"));
    CHECK(!t.startsWith("cb"));
    CHECK(!t.startsWith("casas"));
}

void testRemove() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);
    const TaskId id99 = makeTaskId(99);

    t.insert("casa", id1);
    t.insert("casa", id2);

    CHECK(t.remove("casa", id1));
    CHECK(!t.remove("casa", id1));   // já removida
    CHECK(!t.remove("casa", id99));  // nunca existiu
    CHECK(!t.remove("xyz", id1));    // palavra inexistente
    CHECK(!t.remove("", id1));
    CHECK(t.search("casa"));           // ainda tem a tarefa 2
    CHECK(sameIdsUnordered(t.findTaskIds("casa"), Ids{id2}));

    CHECK(t.remove("casa", id2));    // última associação
    CHECK(!t.search("casa"));
    CHECK(t.empty());
    CHECK(t.size() == 0);
    CHECK(!t.startsWith("c"));         // ramo podado
}

void testRemovePreservesOtherWords() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);

    t.insert("casa", id1);
    t.insert("casaco", id1);

    CHECK(t.remove("casaco", id1));
    CHECK(t.search("casa"));            // palavra-prefixo preservada
    CHECK(!t.startsWith("casac"));      // só o trecho inútil foi podado

    t.insert("cama", id2);
    CHECK(t.remove("casa", id1));
    CHECK(!t.startsWith("cas"));
    CHECK(t.search("cama"));            // ramo irmão intacto
}

void testRemoveWord() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);

    t.insert("casa", id1);
    t.insert("casa", id2);
    t.insert("cama", id1);

    CHECK(t.removeWord("casa"));
    CHECK(!t.search("casa"));
    CHECK(!t.removeWord("casa"));  // já não existe
    CHECK(!t.removeWord(""));
    CHECK(t.search("cama"));

    // O índice reverso também foi atualizado.
    CHECK(sameWordsUnordered(t.wordsOf(id1), Words{"cama"}));
    CHECK(t.wordsOf(id2).empty());
}

void testRemoveTask() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);
    const TaskId id99 = makeTaskId(99);

    t.insert("casa", id1);
    t.insert("bola", id1);
    t.insert("casa", id2);

    CHECK(t.removeTask(id1));
    CHECK(!t.removeTask(id1));   // já removida
    CHECK(!t.removeTask(id99));  // nunca indexada

    CHECK(!t.search("bola"));      // só pertencia à tarefa 1
    CHECK(t.search("casa"));       // ainda pertence à tarefa 2
    CHECK(sameIdsUnordered(t.findTaskIds("casa"), Ids{id2}));
    CHECK(t.wordsOf(id1).empty());
    CHECK(t.size() == 1);
}

void testWordsOf() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id42 = makeTaskId(42);

    t.insert("casa", id1);
    t.insert("bola", id1);

    const Words w = t.wordsOf(id1);
    CHECK(w.size() == 2);
    CHECK(containsWord(w, "casa"));
    CHECK(containsWord(w, "bola"));
    CHECK(t.wordsOf(id42).empty());
}

void testUpdateTask() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);

    t.insert("casa", id1);
    t.insert("bola", id1);
    t.insert("casa", id2);

    t.updateTask(id1, {"casa", "carro"});  // sai "bola", entra "carro"
    CHECK(!t.search("bola"));
    CHECK(t.search("carro"));
    CHECK(sameIdsUnordered(t.findTaskIds("casa"), Ids{id1, id2}));  // "casa" preservada

    const Words w = t.wordsOf(id1);
    CHECK(w.size() == 2);
    CHECK(containsWord(w, "casa"));
    CHECK(containsWord(w, "carro"));

    // Palavra vazia: lança exceção e não altera nada.
    bool threwEmpty = false;
    try {
        t.updateTask(id1, {"nova", ""});
    } catch (const std::invalid_argument&) {
        threwEmpty = true;
    }
    CHECK(threwEmpty);
    CHECK(!t.search("nova"));
    CHECK(t.search("carro"));

    // TaskId::kInvalidId com palavra válida: lança exceção no insert interno.
    bool threwInvalidId = false;
    try {
        t.updateTask(TaskId::kInvalidId, {"janela"});
    } catch (const std::invalid_argument&) {
        threwInvalidId = true;
    }
    CHECK(threwInvalidId);
    CHECK(!t.search("janela"));

    // Lista vazia equivale a removeTask.
    t.updateTask(id1, {});
    CHECK(t.wordsOf(id1).empty());
    CHECK(!t.search("carro"));
    CHECK(sameIdsUnordered(t.findTaskIds("casa"), Ids{id2}));
}

void testAutocomplete() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);
    const TaskId id3 = makeTaskId(3);

    t.insert("casa", id1);
    t.insert("casaco", id1);
    t.insert("carro", id2);
    t.insert("bola", id3);

    // Ordem lexicográfica; inclui o próprio prefixo se for palavra.
    CHECK((t.autocomplete("ca") == Words{"carro", "casa", "casaco"}));
    CHECK((t.autocomplete("casa") == Words{"casa", "casaco"}));
    CHECK(t.autocomplete("zzz").empty());

    // Prefixo vazio lista tudo (0 = sem limite).
    CHECK((t.autocomplete("", 0) == Words{"bola", "carro", "casa", "casaco"}));

    // Limite de resultados.
    CHECK((t.autocomplete("ca", 2) == Words{"carro", "casa"}));
    CHECK(t.autocomplete("", 1).size() == 1);
}

void testSizeEmptyClearAndMove() {
    Trie t;
    const TaskId id1 = makeTaskId(1);
    const TaskId id2 = makeTaskId(2);

    CHECK(t.empty());
    CHECK(t.size() == 0);

    t.insert("casa", id1);
    t.insert("bola", id2);
    CHECK(!t.empty());
    CHECK(t.size() == 2);

    Trie moved(std::move(t));
    CHECK(moved.size() == 2);
    CHECK(moved.search("casa"));
    CHECK(sameWordsUnordered(moved.wordsOf(id1), Words{"casa"}));

    moved.clear();
    CHECK(moved.empty());
    CHECK(moved.size() == 0);
    CHECK(!moved.search("casa"));
    CHECK(moved.wordsOf(id1).empty());  // índice reverso também limpo

    // A Trie continua utilizável após o clear.
    CHECK(moved.insert("casa", id1));
    CHECK(moved.search("casa"));
}

// ---------------------------------------------------------------- runner

struct TestCase {
    const char* name;
    void (*fn)();
};

}  // namespace

int main() {
    const TestCase tests[] = {
        {"insert/search/findTaskIds", testInsertSearchFind},
        {"startsWith", testStartsWith},
        {"remove", testRemove},
        {"remove preserva outras palavras", testRemovePreservesOtherWords},
        {"removeWord", testRemoveWord},
        {"removeTask", testRemoveTask},
        {"wordsOf", testWordsOf},
        {"updateTask", testUpdateTask},
        {"autocomplete", testAutocomplete},
        {"size/empty/clear/move", testSizeEmptyClearAndMove},
    };

    for (const auto& test : tests) {
        const int before = g_failures;
        std::cout << "[ RUN  ] " << test.name << "\n";
        test.fn();
        std::cout << (g_failures == before ? "[  OK  ] " : "[ FAIL ] ")
                  << test.name << "\n";
    }

    std::cout << "\n" << g_checks << " verificações, " << g_failures
              << " falha(s).\n";
    return g_failures == 0 ? 0 : 1;
}