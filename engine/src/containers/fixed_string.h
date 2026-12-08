#pragma once

#include "mstring.h"

template <u16 Capacity>
class FixedString
{
public:
    char str[Capacity];
    u16 size;

    /// @brief Инициализирует строку
    constexpr FixedString() : str{}, size() {}

    /// @brief 
    /// @param str 
    /// @param length 
    constexpr FixedString(const char* s, u32 length = 0) {
        if (length > Capacity) return;
        size = length ? length : MString::Length(s);
        if (length > Capacity) return;

        MemorySystem::CopyMem(str, s, size);
        str[size] = '\0';
    }

    FixedString& operator=(const char* s) {
        size = MString::Length(s);
        if (size > Capacity) {
            size = 0;
            return *this;
        } 
        MemorySystem::CopyMem(str, s, size);
        str[size] = '\0';
        return *this;
    }

    void Clear() {
        str[0] = '\0';
        size = 0;
    }

    ~FixedString() = default;
};
