#pragma once

#include <stdint.h>

#undef BIG_ENDIAN
#undef LITTLE_ENDIAN

#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && \
    __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define BIG_ENDIAN 1
#define LITTLE_ENDIAN 0
#else
#define BIG_ENDIAN 0
#define LITTLE_ENDIAN 1
#endif

inline int16_t bswap(int16_t x) {
    return ((x & 0xFF00) >> 8) | (x << 8);
}

inline uint16_t bswap(uint16_t x) {
    return ((x & 0xFF00) >> 8) | (x << 8);
}

inline int32_t bswap(int32_t x) {
    return ((x & 0xFF000000) >> 24) | ((x & 0x00FF0000) >> 8) | ((x & 0x0000FF00) << 8) | (x << 24);
}

inline uint32_t bswap(uint32_t x) {
    return ((x & 0xFF000000) >> 24) | ((x & 0x00FF0000) >> 8) | ((x & 0x0000FF00) << 8) | (x << 24);
}

template <typename T>
inline T from_little_endian(T x) {
    return BIG_ENDIAN ? bswap(x) : x;
}

template <typename T>
inline T to_little_endian(T x) {
    return BIG_ENDIAN ? bswap(x) : x;
}

template <typename T>
inline T from_big_endian(T x) {
    return LITTLE_ENDIAN ? bswap(x) : x;
}

template <typename T>
inline T to_big_endian(T x) {
    return LITTLE_ENDIAN ? bswap(x) : x;
}

template <typename T>
struct big_endian {
    T m_value;

    T get() {
        return from_big_endian<T>(m_value);
    }

    void set(T value) {
        m_value = to_big_endian<T>(value);
    }

    operator T() {
        return get();
    }

    big_endian& operator=(const T& value) {
        set(value);
        return *this;
    }
} __attribute__((packed));