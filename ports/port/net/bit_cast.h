/* std::bit_cast for GCC 10 (Debian bullseye's g++, for the Linux and MiSTer builds), which has neither it
   nor __builtin_bit_cast; zpp_bits takes this one */
#ifndef MVC2_BIT_CAST_H
#define MVC2_BIT_CAST_H
#if defined(__cplusplus) && !defined(__cpp_lib_bit_cast) && defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 11
#include <cstring>
#include <type_traits>
#define __cpp_lib_bit_cast 201806L
namespace std {
template <class To, class From>
inline enable_if_t<sizeof(To) == sizeof(From) && is_trivially_copyable_v<To> && is_trivially_copyable_v<From>, To>
bit_cast(const From& from) noexcept {
    To to;
    memcpy(&to, &from, sizeof to);
    return to;
}
}
#endif
#endif
