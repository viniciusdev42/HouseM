#ifndef LEVENSHTEIN_HPP
#define LEVENSHTEIN_HPP

#include <algorithm>
#include <cstddef>

#include "../../core/view/string_view.hpp"
#include "../../core/array/dynamic_array.hpp"

namespace levenshtein {

using LevenView = ::string_view::StringView;
using LevenArray = ::dynamic_array::LevenshteinMatrix;

LevenArray levenshtein_matrix(LevenView a, LevenView b);

std::size_t levenshtein_distance(LevenView a, LevenView b);

double levenshtein_similarity(LevenView a, LevenView b);

}  // namespace levenshtein

#endif  // LEVENSHTEIN_HPP
