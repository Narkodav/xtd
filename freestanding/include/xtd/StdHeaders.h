// This is all the std headers the library uses

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <float.h>
#include <stdarg.h>
#include <new>               // placement new, align_val_t, nothrow_t
#include <initializer_list>  // compiler-required
#include <compare>           // compiler-required (<=>)
#include <version>           // __cpp_lib_* macros
#include <source_location>
#include <atomic>

// Not essential, possibly can be reimplemented
#include <concepts>
#include <type_traits>
#include <cstring>
#include <utility>
#include <stdexcept>
#include <bit>
#include <cmath>

// Checks, the code is unusable if some of these are not true, generally means that the library is for x86_64 desktop platforms
// The xtd library is generally meant for PC desktop platforms, using it anywhere else unless explicitly specified may or may not work
static_assert(CHAR_BIT == 8, "xtd does not support platforms where bytes are not 8 bits");