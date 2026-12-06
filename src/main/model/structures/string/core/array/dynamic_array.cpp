#include "dynamic_array.hpp"

#include <algorithm>
#include <limits>

namespace dynamic_array {

// ============================================================================
// 2. Sequências de caracteres
// ============================================================================

namespace text {

CharArray make_char_array(ArrayView content) {
    CharArray result;
    result.reserve(content.size());
    result.append(content.data(), content.size());
    return result;
}

void append_text(CharArray& target, ArrayView content) {
    target.append(content.data(), content.size());
}

ArrayView as_view(const CharArray& array) noexcept {
    return ArrayView(array.data(), array.size());
}

std::string to_string(const CharArray& array) {
    return std::string(array.data(), array.size());
}

CharArray substring(const CharArray& array, std::size_t position, std::size_t length) {
    if (position > array.size()) {
        throw std::out_of_range("Text::substring: posicao " + std::to_string(position) +
                                " maior que o tamanho " + std::to_string(array.size()));
    }
    const std::size_t effective = std::min(length, array.size() - position);
    CharArray result;
    result.reserve(effective);
    result.append(array.data() + position, effective);
    return result;
}

}  // namespace text

// ============================================================================
// 5. Tabelas auxiliares
// ============================================================================

namespace {

std::uint64_t mul_mod(std::uint64_t a, std::uint64_t b, std::uint64_t modulus) noexcept {
#if defined(__SIZEOF_INT128__)
    return static_cast<std::uint64_t>((static_cast<unsigned __int128>(a) * b) % modulus);
#else
    std::uint64_t res = 0;
    a %= modulus;
    while (b > 0) {
        if (b & 1ULL) {
            res = (res >= modulus - a) ? (res - (modulus - a)) : (res + a);
        }
        b >>= 1;
        if (b > 0) {
            a = (a >= modulus - a) ? (a - (modulus - a)) : (a + a);
        }
    }
    return res;
#endif
}

std::uint64_t pow_mod(std::uint64_t base, std::size_t exponent, std::uint64_t modulus) noexcept {
    if (modulus == 1) return 0;
    std::uint64_t result = 1;
    base %= modulus;
    while (exponent > 0) {
        if (exponent & 1ULL) result = mul_mod(result, base, modulus);
        base = mul_mod(base, base, modulus);
        exponent >>= 1;
    }
    return result;
}

}  // namespace

namespace tables {

KMPTable make_kmp_table(std::size_t pattern_length) {
    KMPTable table;
    table.failure.resize(pattern_length, 0);
    return table;
}

BoyerMooreTables make_boyer_moore_tables(std::size_t pattern_length) {
    if (pattern_length == std::numeric_limits<std::size_t>::max()) {
        throw std::length_error("make_boyer_moore_tables: tamanho excede o limite");
    }
    BoyerMooreTables tables;
    tables.bad_character.resize(BoyerMooreTables::kAlphabetSize, -1);
    tables.good_suffix_shift.resize(pattern_length + 1, 0);
    tables.suffix_border.resize(pattern_length + 1, 0);
    return tables;
}

RabinKarpTable make_rabin_karp_table(std::size_t text_length, std::size_t pattern_length,
                                     std::uint64_t base, std::uint64_t modulus) {
    constexpr std::uint64_t kMaxModulus = std::uint64_t{1} << 32;
    if (modulus == 0 || modulus > kMaxModulus) {
        throw std::invalid_argument("make_rabin_karp_table: modulo deve estar em [1, 2^32]");
    }
    RabinKarpTable table;
    table.base = base % modulus;
    table.modulus = modulus;
    table.high_order_factor =
        pattern_length == 0 ? (1 % modulus) : pow_mod(table.base, pattern_length - 1, modulus);
    const std::size_t windows =
        text_length >= pattern_length ? text_length - pattern_length + 1 : 0;
    table.window_hashes.resize(windows, 0);
    return table;
}

LevenshteinMatrix make_levenshtein_matrix(std::size_t length_a, std::size_t length_b) {
    constexpr std::size_t kMax = std::numeric_limits<std::size_t>::max();
    if (length_a == kMax || length_b == kMax) {
        throw std::length_error("make_levenshtein_matrix: tamanho excede o limite");
    }
    return LevenshteinMatrix(length_a + 1, length_b + 1, 0);
}

}  // namespace tables

}  // namespace dynamic_array