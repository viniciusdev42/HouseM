#ifndef KMP_HPP
#define KMP_HPP

#include <cstddef> 

#include "../../core/view/string_view.hpp"
#include "../../core/array/dynamic_array.hpp"

namespace kmp {

using KView = ::string_view::StringView;
using DynamicK = ::dynamic_array::IndexArray;

DynamicK computeLPS(KView pattern);

DynamicK search(KView text, KView pattern);

}  // namespace kmp

#endif  // KMP_HPP
