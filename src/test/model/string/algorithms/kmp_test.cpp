/*

g++ -std=c++17 -I../../../main kmp_test.cpp 
../../../main/model/structures/string/algorithms/kmp/kmp.cpp 
../../../main/model/structures/string/core/view/string_view.cpp 
../../../main/model/structures/string/core/array/dynamic_array.cpp -o kmp_test

*/

#include <cstddef>
#include <iostream>

#include "../../../../main/model/structures/string/algorithms/kmp/kmp.hpp"

namespace {

int g_total = 0;
int g_failed = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++g_total;                                                              \
        if (!(condition)) {                                                     \
            ++g_failed;                                                         \
            std::cerr << "  FALHOU (linha " << __LINE__ << "): " #condition     \
                      << std::endl;                                             \
        }                                                                       \
    } while (false)

using KView = ::kmp::KView;
using Result = ::kmp::DynamicK;

void report(const char* name, int failedBefore) {
    std::cout << (g_failed == failedBefore ? "[OK]    " : "[FALHA] ") << name
              << std::endl;
}

// ----------------------------------------------------------------------------
// computeLPS
// ----------------------------------------------------------------------------

void testLpsEmptyPattern() {
    Result lps = kmp::computeLPS(KView(""));
    CHECK(lps.empty());
}

void testLpsSingleChar() {
    CHECK(kmp::computeLPS(KView("a")) == (Result{0}));
}

void testLpsNoRepeatedPrefix() {
    CHECK(kmp::computeLPS(KView("abcd")) == (Result{0, 0, 0, 0}));
}

void testLpsAllEqualChars() {
    CHECK(kmp::computeLPS(KView("aaaa")) == (Result{0, 1, 2, 3}));
}

void testLpsRepeatedBlock() {
    CHECK(kmp::computeLPS(KView("abab")) == (Result{0, 0, 1, 2}));
}

void testLpsFallbackCase() {
    // Exercita o recuo via lps[prefixLength - 1].
    CHECK(kmp::computeLPS(KView("aabaaab")) == (Result{0, 1, 0, 1, 2, 2, 3}));
}

// ----------------------------------------------------------------------------
// search
// ----------------------------------------------------------------------------

void testSearchSingleMatch() {
    CHECK(kmp::search(KView("abxabcabcaby"), KView("abcaby")) == (Result{6}));
}

void testSearchMatchAtStartAndEnd() {
    CHECK(kmp::search(KView("abcxxabc"), KView("abc")) == (Result{0, 5}));
}

void testSearchMultipleMatches() {
    CHECK(kmp::search(KView("abcabcabc"), KView("abc")) == (Result{0, 3, 6}));
}

void testSearchOverlappingMatches() {
    CHECK(kmp::search(KView("aaaaa"), KView("aa")) == (Result{0, 1, 2, 3}));
    CHECK(kmp::search(KView("ababa"), KView("aba")) == (Result{0, 2}));
}

void testSearchNoMatch() {
    CHECK(kmp::search(KView("abcdef"), KView("xyz")).empty());
    CHECK(kmp::search(KView("aaaa"), KView("aaab")).empty());
}

void testSearchSingleCharPattern() {
    CHECK(kmp::search(KView("banana"), KView("a")) == (Result{1, 3, 5}));
}

void testSearchPatternEqualsText() {
    CHECK(kmp::search(KView("abc"), KView("abc")) == (Result{0}));
}

void testSearchPatternLongerThanText() {
    CHECK(kmp::search(KView("ab"), KView("abc")).empty());
}

void testSearchEmptyInputs() {
    CHECK(kmp::search(KView(""), KView("a")).empty());
    CHECK(kmp::search(KView("abc"), KView("")).empty());
    CHECK(kmp::search(KView(""), KView("")).empty());
}

void testSearchIsCaseSensitive() {
    CHECK(kmp::search(KView("ABC abc"), KView("abc")) == (Result{4}));
}

}  // namespace

#define RUN(test)                      \
    do {                               \
        int before = g_failed;         \
        test();                        \
        report(#test, before);         \
    } while (false)

int main() {
    // computeLPS
    RUN(testLpsEmptyPattern);
    RUN(testLpsSingleChar);
    RUN(testLpsNoRepeatedPrefix);
    RUN(testLpsAllEqualChars);
    RUN(testLpsRepeatedBlock);
    RUN(testLpsFallbackCase);

    // search
    RUN(testSearchSingleMatch);
    RUN(testSearchMatchAtStartAndEnd);
    RUN(testSearchMultipleMatches);
    RUN(testSearchOverlappingMatches);
    RUN(testSearchNoMatch);
    RUN(testSearchSingleCharPattern);
    RUN(testSearchPatternEqualsText);
    RUN(testSearchPatternLongerThanText);
    RUN(testSearchEmptyInputs);
    RUN(testSearchIsCaseSensitive);

    std::cout << "\n" << (g_total - g_failed) << "/" << g_total
              << " verificacoes passaram." << std::endl;
    return g_failed == 0 ? 0 : 1;
}