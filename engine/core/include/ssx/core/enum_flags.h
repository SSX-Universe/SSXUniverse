#pragma once

#include <type_traits>

// Defines |, & and HasFlag for a scoped enum used as a bit set.
// Use inside the enum's namespace, right after the enum definition.
#define SSX_ENUM_FLAGS(E)                                                                   \
  constexpr E operator|(E a, E b) {                                                         \
    using U = std::underlying_type_t<E>;                                                    \
    return static_cast<E>(static_cast<U>(a) | static_cast<U>(b));                           \
  }                                                                                         \
  constexpr E operator&(E a, E b) {                                                         \
    using U = std::underlying_type_t<E>;                                                    \
    return static_cast<E>(static_cast<U>(a) & static_cast<U>(b));                           \
  }                                                                                         \
  constexpr bool HasFlag(E value, E flag) {                                                 \
    using U = std::underlying_type_t<E>;                                                    \
    return (static_cast<U>(value) & static_cast<U>(flag)) != 0;                             \
  }
