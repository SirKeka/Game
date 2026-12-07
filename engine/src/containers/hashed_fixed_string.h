#pragma once
#include "mstring.h"

// Функция FNV-1a (32-bit), работающая как на этапе компиляции, так и в рантайме
constexpr u32 HashFNV1a(Substring sv) noexcept {
    u32 hash = 2166136261u; // FNV offset basis
    for (u64 i = 0; i < sv.size; i++) {
        hash ^= (u8)sv.data[i];
        hash *= 16777619u;       // FNV prime
    }
    return hash;
}

template <u64 Capacity>
struct HashedFixedString {
    char data[Capacity] = {};
    u32 hash = 2166136261u; // Хэш пустой строки по умолчанию
    u16 length = 0;         // u16 экономит память (хватит до 65535 символов)

    constexpr HashedFixedString() noexcept = default;

    constexpr HashedFixedString(Substring sv) noexcept {
        length = (u16)(MMIN(sv.size, Capacity));
        for (u64 i = 0; i < length; ++i) {
            data[i] = sv.data[i];
        }
        data[length] = '\0';
        // Считаем хэш только от реально записанной части строки
        hash = HashFNV1a(sv);
    }

    constexpr HashedFixedString(const char* str) noexcept 
        : HashedFixedString({.size = MString::Length(str) + 1, .data = str}) {}

    // Сравнение за 1 инструкцию (сравниваем только 32-битные числа)
    constexpr bool operator==(const HashedFixedString& other) const noexcept {
        return hash == other.hash;
    }

    // Удобное сравнение с сырым хэшем (например, для switch-case)
    constexpr bool operator==(u32 otherHash) const noexcept {
        return hash == otherHash;
    }

    constexpr operator Substring() const noexcept {
        return { data, length };
    }

    constexpr const char* c_str() const noexcept { return data; }
    constexpr u32 GetHash() const noexcept { return hash; }
};

// Пользовательский литерал для удобного создания хэшей в коде: "Wood"_hash
constexpr u32 operator""_hash(const char* str, u64 len) noexcept {
    return HashFNV1a(Substring{ .size = (u32)len, .data = str });
}