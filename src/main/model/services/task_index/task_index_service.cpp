#include "task_index_service.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>

#include "../../structures/string/algorithms/boyer/boyer_moore.hpp"
#include "../../structures/string/algorithms/kmp/kmp.hpp"
#include "../../structures/string/algorithms/levenshtein/levenshtein.hpp"
#include "../../structures/string/algorithms/karp/rabin_karp.hpp"
#include "../../structures/string/normalization/normalizer.hpp"
#include "../../structures/string/tokenization/tokenizer.hpp"

namespace task_index {

namespace {

constexpr std::size_t kIdDigits = 6;
constexpr std::size_t kMinWordLength = 3;
constexpr std::size_t kBoyerMooreMinPattern = 5;
constexpr int kSlotsPerMinute = 16;

std::string padded(long long value, int width)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%0*lld", width, value);
    return buffer;
}

long long epochSeconds(task::Task::TimePoint timePoint)
{
    return std::chrono::duration_cast<std::chrono::seconds>(timePoint.time_since_epoch()).count();
}

// Prazo ordenável como texto; sem prazo vai para o fim.
std::string deadlineKey(const task::Task& task)
{
    if (!task.deadline())
        return std::string(20, '9');
    return padded(std::max<long long>(0, epochSeconds(*task.deadline())), 20);
}

std::string idSuffix(std::size_t index)
{
    return padded(static_cast<long long>(index), static_cast<int>(kIdDigits));
}

std::size_t indexFromKey(const std::string& key)
{
    return static_cast<std::size_t>(std::stoull(key.substr(key.size() - kIdDigits)));
}

std::uint32_t fnv1a(const std::string& text)
{
    std::uint32_t hash = 2166136261u;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 16777619u;
    }
    return hash;
}

std::vector<std::string> tokens(const std::string& text)
{
    tokenizer::text::TokenizerOptions options;
    options.punctuation = tokenizer::text::PunctuationMode::Discard;
    tokenizer::Tokenizer tokenizer(options);
    return tokenizer.tokenize(::string_view::StringView(text));
}

std::string caseFolded(const std::string& text)
{
    const normalizer::Normalizer normalizer;
    const normalizer::NormalizerBuffer folded = normalizer.caseFold(::string_view::StringView(text));
    return folded.str();
}

std::string trimmed(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// Busca `pattern` em `text`: Boyer-Moore para padrões longos, KMP para curtos.
bool containsPattern(const std::string& text, const std::string& pattern)
{
    if (pattern.empty())
        return true;
    if (pattern.size() >= kBoyerMooreMinPattern) {
        const boyer_moore::BoyerMoore matcher{::string_view::StringView(pattern)};
        return matcher.contains(::string_view::StringView(text));
    }
    return kmp::search(::string_view::StringView(text), ::string_view::StringView(pattern)).size() > 0;
}

}  // namespace

std::string TaskIndexService::normalize(const std::string& text)
{
    const normalizer::Normalizer normalizer;
    const normalizer::NormalizerBuffer result = normalizer.normalize(::string_view::StringView(text));
    return result.str();
}

void TaskIndexService::rebuild(const std::vector<task::Task>& tasks,
                               const std::unordered_set<std::string>& blockedIds,
                               TimePoint now)
{
    tasks_ = tasks;
    searchText_.clear();
    normTitles_.clear();
    byId_ = HashTable();
    next_ = PriorityList();
    byPriority_ = AVLTree<std::string>();
    byDeadline_ = AVLTree<std::string>();
    byName_ = AVLTree<std::string>();
    dueTree_ = BTree(3);
    dueSlots_ = HashTable();
    words_ = Trie();
    titleHashes_ = digital_search::DigitalSearchTree<std::uint32_t>();

    for (std::size_t i = 0; i < tasks_.size(); ++i) {
        const task::Task& task = tasks_[i];
        const std::string& id = task.id().value();
        const std::string done = task.isCompleted() ? "1" : "0";
        const int priority = static_cast<int>(task.priority());
        const std::string inverted = std::to_string(3 - priority);

        const std::string normTitle = normalize(task.title());
        normTitles_.push_back(normTitle);
        searchText_.push_back(normTitle + " " + normalize(task.description()));

        // Tabela hash: id -> posição.
        byId_.insert(id, static_cast<int>(i));

        // AVL: três ordenações. A chave termina com a posição (desempate único).
        byPriority_.insert(done + inverted + deadlineKey(task) + idSuffix(i));
        byDeadline_.insert(done + deadlineKey(task) + inverted + idSuffix(i));
        byName_.insert(done + normTitle + '\x01' + idSuffix(i));

        // DST: hash do título normalizado.
        titleHashes_.Insert(fnv1a(normTitle));

        // Trie: palavras do título e da descrição (com acento, em minúsculas).
        for (const std::string& word : tokens(caseFolded(task.title() + " " + task.description()))) {
            if (word.size() >= kMinWordLength)
                words_.insert(word, task::TaskId(std::to_string(i + 1)));
        }

        if (task.isCompleted())
            continue;

        // B-Tree: prazo em minutos, com algumas posições por minuto.
        if (task.deadline()) {
            const long long minute = std::max<long long>(0, epochSeconds(*task.deadline()) / 60);
            int key = static_cast<int>(minute * kSlotsPerMinute);
            while (!dueTree_.insert(key))
                ++key;
            dueSlots_.insert(std::to_string(key), static_cast<int>(i));
        }

        // Heap: prioridade domina; depois, quanto mais perto o prazo, melhor.
        if (blockedIds.count(id) == 0) {
            int urgency = 0;
            if (task.deadline()) {
                const long long hours = std::chrono::duration_cast<std::chrono::hours>(
                                            *task.deadline() - now).count();
                urgency = 999999 - static_cast<int>(std::clamp<long long>(hours, 0, 999999));
            }
            next_.insert(Element{static_cast<int>(i), id, priority * 1000000 + urgency});
        }
    }
}

const task::Task* TaskIndexService::findById(const std::string& id) const
{
    const std::optional<int> position = byId_.search(id);
    if (!position || *position < 0 || static_cast<std::size_t>(*position) >= tasks_.size())
        return nullptr;
    return &tasks_[static_cast<std::size_t>(*position)];
}

std::optional<std::string> TaskIndexService::nextTaskId() const
{
    if (next_.empty())
        return std::nullopt;
    return next_.peek().name;
}

std::vector<std::string> TaskIndexService::orderedIds(SortMode mode) const
{
    const AVLTree<std::string>* tree = &byPriority_;
    if (mode == SortMode::Deadline)
        tree = &byDeadline_;
    else if (mode == SortMode::Name)
        tree = &byName_;

    std::vector<std::string> result;
    result.reserve(tasks_.size());
    tree->inOrder([&](const std::string& key) {
        result.push_back(tasks_[indexFromKey(key)].id().value());
    });
    return result;
}

std::vector<std::string> TaskIndexService::dueBetween(TimePoint from, TimePoint to) const
{
    std::vector<std::string> result;
    if (to <= from)
        return result;

    const long long fromMinute = std::max<long long>(0, epochSeconds(from) / 60);
    // `to` é exclusivo: o último minuto incluído é o anterior a ele.
    const long long toMinute = std::max<long long>(0, (epochSeconds(to) - 1) / 60);
    const int low = static_cast<int>(fromMinute * kSlotsPerMinute);
    const int high = static_cast<int>(toMinute * kSlotsPerMinute + kSlotsPerMinute - 1);

    for (int key : dueTree_.rangeSearch(low, high)) {
        const std::optional<int> position = dueSlots_.search(std::to_string(key));
        if (!position)
            continue;
        const task::Task& task = tasks_[static_cast<std::size_t>(*position)];
        if (task.deadline() && *task.deadline() >= from && *task.deadline() < to)
            result.push_back(task.id().value());
    }
    return result;
}

std::vector<std::string> TaskIndexService::search(const std::string& query) const
{
    std::vector<std::string> words;
    for (const std::string& word : tokens(normalize(query)))
        if (!word.empty())
            words.push_back(word);

    std::vector<std::string> result;
    if (words.empty())
        return result;

    for (std::size_t i = 0; i < tasks_.size(); ++i) {
        const bool all = std::all_of(words.begin(), words.end(), [&](const std::string& word) {
            return containsPattern(searchText_[i], word);
        });
        if (all)
            result.push_back(tasks_[i].id().value());
    }
    return result;
}

std::vector<std::string> TaskIndexService::suggestWords(const std::string& prefix,
                                                        std::size_t maxResults) const
{
    const std::string folded = caseFolded(trimmed(prefix));
    if (folded.empty())
        return {};

    std::vector<std::string> result;
    for (const std::string& word : words_.autocomplete(folded, maxResults + 1)) {
        if (word != folded)
            result.push_back(word);
        if (result.size() >= maxResults)
            break;
    }
    return result;
}

std::optional<std::string> TaskIndexService::didYouMean(const std::string& query) const
{
    const std::vector<std::string> queryWords = tokens(normalize(query));
    if (queryWords.empty())
        return std::nullopt;
    const std::string& target = queryWords.back();
    if (target.size() < kMinWordLength)
        return std::nullopt;

    std::optional<std::string> best;
    double bestScore = 0.6;  // parecido o bastante
    for (const std::string& word : words_.autocomplete("")) {
        const std::string plain = normalize(word);
        if (plain == target)
            return std::nullopt;  // a palavra existe; não há o que corrigir
        const double score = levenshtein::levenshtein_similarity(::string_view::StringView(plain),
                                                                  ::string_view::StringView(target));
        if (score > bestScore) {
            bestScore = score;
            best = word;
        }
    }
    return best;
}

std::optional<std::string> TaskIndexService::findSimilarTitle(const std::string& title,
                                                              const std::string& ignoreId) const
{
    const std::string wanted = normalize(trimmed(title));
    if (wanted.empty())
        return std::nullopt;

    auto candidates = [&](auto&& test) -> std::optional<std::string> {
        for (std::size_t i = 0; i < tasks_.size(); ++i) {
            const task::Task& task = tasks_[i];
            if (task.isCompleted() || task.id().value() == ignoreId)
                continue;
            if (test(normTitles_[i]))
                return task.title();
        }
        return std::nullopt;
    };

    // 1) Digital Search Tree: o mesmo título aparece?
    if (titleHashes_.Contains(fnv1a(wanted))) {
        if (auto same = candidates([&](const std::string& other) { return other == wanted; }))
            return same;
    }

    // 2) Rabin-Karp: um título contém o outro.
    if (auto contained = candidates([&](const std::string& other) {
            const std::string& shorter = other.size() < wanted.size() ? other : wanted;
            const std::string& longer = other.size() < wanted.size() ? wanted : other;
            if (shorter.size() < 6 || shorter.size() * 2 < longer.size())
                return false;
            return rabin_karp::find_first(::string_view::StringView(longer),
                                         ::string_view::StringView(shorter)).has_value();
        })) {
        return contained;
    }

    // 3) Levenshtein: erro de digitação.
    return candidates([&](const std::string& other) {
        if (other.size() < 4 || wanted.size() < 4)
            return false;
        return levenshtein::levenshtein_similarity(::string_view::StringView(other),
                                                   ::string_view::StringView(wanted)) >= 0.8;
    });
}

}  // namespace task_index
