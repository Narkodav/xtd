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

// Not essential, possibly can be reimplemented
#include <concepts>
#include <type_traits>
#include <cstring>
#include <utility>
#include <stdexcept>
#include <bit>