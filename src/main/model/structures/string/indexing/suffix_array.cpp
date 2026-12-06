#include "suffix_array.hpp"

namespace suffix_array {

    SuffixArray::SuffixArray(SuffixView text)
        : text_(text) {
        buildSuffixArray();
        buildLcp();
    }

    /// Tamanho do texto (e do suffix array).
    SuffixArray::size_type SuffixArray::size() const noexcept {
        return sa_.size();
    }

    /// Posição inicial do i-ésimo menor sufixo (ordem lexicográfica).
    int SuffixArray::operator[](size_type i) const noexcept {
        return sa_[i];
    }

    /// Vetor de sufixos completo.
    const std::vector<int>& SuffixArray::suffixArray() const noexcept {
        return sa_;
    }

    /// rank()[i] = posição do sufixo que começa em i dentro do suffix array.
    const std::vector<int>& SuffixArray::rank() const noexcept {
        return rank_;
    }

    /// lcp()[i] = tamanho do maior prefixo comum entre sa[i] e sa[i-1]; lcp()[0] = 0.
    const std::vector<int>& SuffixArray::lcp() const noexcept {
        return lcp_;
    }

    // ------------------------------------------------------------------
    //    Prefix Doubling
    // ------------------------------------------------------------------
    void SuffixArray::buildSuffixArray() {
        const int n = static_cast<int>(text_.size());
        sa_.assign(n, 0);
        rank_.assign(n, 0);
        if (n == 0) return;

        std::vector<int> sortedBySecondKey(n);
        std::vector<int> newRank(n);
        std::vector<int> counter(std::max(n, kAlphabetSize) + 1);

        int classes = sortByFirstCharacter(counter);

        for (long long k = 1; k < n && classes < n; k <<= 1) {
            const int step = static_cast<int>(k);
            orderBySecondKey(step, sortedBySecondKey);
            countingSortByFirstKey(sortedBySecondKey, classes, counter);
            classes = recomputeRanks(step, newRank);
            rank_.swap(newRank);
        }
    }

    /// Ordena os sufixos pelo primeiro caractere e inicializa rank_.
    /// Retorna a quantidade de classes de equivalência distintas.
    int SuffixArray::sortByFirstCharacter(std::vector<int>& counter) {
        const int n = static_cast<int>(text_.size());

        std::fill(counter.begin(), counter.begin() + kAlphabetSize, 0);
        for (int i = 0; i < n; ++i) ++counter[charAt(i)];
        for (int c = 1; c < kAlphabetSize; ++c) counter[c] += counter[c - 1];
        for (int i = n - 1; i >= 0; --i) sa_[--counter[charAt(i)]] = i;

        int classes = 1;
        rank_[sa_[0]] = 0;
        for (int i = 1; i < n; ++i) {
            if (charAt(sa_[i]) != charAt(sa_[i - 1])) ++classes;
            rank_[sa_[i]] = classes - 1;
        }
        return classes;
    }

    /// Gera os sufixos ordenados pela segunda metade (chave i + k).
    /// Sufixos com i + k >= n têm segunda chave vazia (menor possível) e vêm primeiro.
    void SuffixArray::orderBySecondKey(int k, std::vector<int>& out) const noexcept {
        const int n = static_cast<int>(text_.size());
        int p = 0;
        for (int i = n - k; i < n; ++i) out[p++] = i;
        for (int i = 0; i < n; ++i) {
            if (sa_[i] >= k) out[p++] = sa_[i] - k;
        }
    }

    /// Counting Sort estável pela primeira chave (rank_[i]) sobre a ordem da segunda chave.
    void SuffixArray::countingSortByFirstKey(const std::vector<int>& bySecondKey,
                                             int classes,
                                             std::vector<int>& counter) noexcept {
        const int n = static_cast<int>(text_.size());

        std::fill(counter.begin(), counter.begin() + classes, 0);
        for (int i = 0; i < n; ++i) ++counter[rank_[i]];
        for (int c = 1; c < classes; ++c) counter[c] += counter[c - 1];
        for (int i = n - 1; i >= 0; --i) {
            const int suffix = bySecondKey[i];
            sa_[--counter[rank_[suffix]]] = suffix;
        }
    }

    /// Recalcula os ranks com base nos pares (rank[i], rank[i + k]).
    /// Retorna o novo número de classes.
    int SuffixArray::recomputeRanks(int k, std::vector<int>& newRank) const noexcept {
        const int n = static_cast<int>(text_.size());

        int classes = 1;
        newRank[sa_[0]] = 0;
        for (int i = 1; i < n; ++i) {
            const int prev = sa_[i - 1];
            const int curr = sa_[i];
            if (rank_[prev] != rank_[curr] || secondKey(prev, k) != secondKey(curr, k)) {
                ++classes;
            }
            newRank[curr] = classes - 1;
        }
        return classes;
    }

    int SuffixArray::secondKey(int i, int k) const noexcept {
        return (i + k < static_cast<int>(text_.size())) ? rank_[i + k] : -1;
    }

    int SuffixArray::charAt(int i) const noexcept {
        return static_cast<unsigned char>(text_[i]);
    }

    // ------------------------------------------------------------------
    //  LCP (Kasai)
    // ------------------------------------------------------------------
    void SuffixArray::buildLcp() noexcept {
        const int n = static_cast<int>(text_.size());
        lcp_.assign(n, 0);

        int h = 0;
        for (int i = 0; i < n; ++i) {
            if (rank_[i] > 0) {
                const int j = sa_[rank_[i] - 1];
                while (i + h < n && j + h < n && text_[i + h] == text_[j + h]) ++h;
                lcp_[rank_[i]] = h;
                if (h > 0) --h;
            } else {
                h = 0;
            }
        }
    }

} // namespace suffix_array