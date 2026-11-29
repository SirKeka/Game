#pragma once

// Беззнаковые типы int.
typedef unsigned char u8;       // Беззнаковое  8-битное целое число
typedef unsigned short u16;     // Беззнаковое 16-битное целое число
typedef unsigned int u32;       // Беззнаковое 32-битное целое число
typedef unsigned long long u64; // Беззнаковое 64-битное целое число

// Знаковые типы int.
typedef signed char i8;         //  8-битное целое число со знаком
typedef signed short i16;       // 16-битное целое число со знаком
typedef signed int i32;         // 32-битное целое число со знаком
typedef signed long long i64;   // 64-битное целое число со знаком

// Типы с плавающей запятой
typedef float  f32;             // 32-битное число с плавающей запятой
typedef double f64;             // 64-битное число с плавающей запятой

// Логические типы
typedef int b32;                // 32-битный логический тип, используемый для API, которые этого требуют.

// Правильно определять статические утверждения.
#if defined(__clang__) || defined(__GNUC__)
#define STATIC_ASSERT _Static_assert
#else
#define STATIC_ASSERT static_assert
#endif

#if defined(__clang__)
#define RESTRICT __restrict__
#else
#define RESTRICT __restrict
#endif

// Убедитесь, что все типы имеют правильный размер..
STATIC_ASSERT(sizeof(u8)  == 1, "Ожидается u8 будет 1 байт.");                      // Утверждение, что  u8 имеет размер 1 байт.
STATIC_ASSERT(sizeof(u16) == 2, "Ожидается размер u16 составит 2 байта.");          // Утверждение, что u16 имеет размер 2 байта.
STATIC_ASSERT(sizeof(u32) == 4, "Ожидается размер u32 составит 4 байта.");          // Утверждение, что u32 имеет размер 4 байта.
STATIC_ASSERT(sizeof(u64) == 8, "Ожидается размер u64 составит 8 байт.");           // Утверждение, что u64 имеет размер 8 байт.

STATIC_ASSERT(sizeof(i8)  == 1, "Ожидается i8 будет 1 байт.");                      // Утверждение, что i8  имеет размер 1 байт.
STATIC_ASSERT(sizeof(i16) == 2, "Ожидается размер i16 составит 2 байта.");          // Утверждение, что i16 имеет размер 2 байта.
STATIC_ASSERT(sizeof(i32) == 4, "Ожидается i32 будет 4 байта.");                    // Утверждение, что i32 имеет размер 4 байта.
STATIC_ASSERT(sizeof(i64) == 8, "Ожидается i64 будет 8 байт.");                     // Утверждение, что i64 имеет размер 8 байт.

STATIC_ASSERT(sizeof(f32) == 4, "Ожидается, что f32 будет иметь размер 4 байта.");  // Утверждение, что f32 имеет размер 4 байта.
STATIC_ASSERT(sizeof(f64) == 8, "Ожидается, что f64 будет иметь размер 8 байт.");   // Утверждение, что f64 имеет размер 8 байта.

// Любой установленный для этого идентификатор следует считать 
// недействительным и фактически не указывающим на реальный объект.
namespace INVALID
{   
    constexpr u8  U8ID  = 255U;
    constexpr u16 U16ID = 65535U;
    constexpr u32 ID    = 4294967295U;
    constexpr u64 U64ID = 18446744073709551615ULL;
} // namespace INVALID

//#define INVALID_ID_U64 18446744073709551615UL
//#define INVALID_ID 4294967295U
//#define INVALID_ID_U16 65535U
//#define INVALID_ID_U8 255U

// Обнаружение платформы
#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) 
#define MPLATFORM_WINDOWS 1
#ifndef _WIN64
#error "Для Windows требуется 64-битная версия!"
#endif
#elif defined(__linux__) || defined(__gnu_linux__)
// Linux OS
#define MPLATFORM_LINUX 1
#if defined(__ANDROID__)
#define MPLATFORM_ANDROID 1
#endif
#elif defined(__unix__)
// Поймайте все, что не поймано вышеперечисленным.
#define MPLATFORM_UNIX 1
#elif defined(_POSIX_VERSION)
// Posix
#define MPLATFORM_POSIX 1
#elif __APPLE__
// Apple platforms
#define MPLATFORM_APPLE 1
#include <TargetConditionals.h>
#if TARGET_IPHONE_SIMULATOR
// iOS Simulator
#define MPLATFORM_IOS 1
#define MPLATFORM_IOS_SIMULATOR 1
#elif TARGET_OS_IPHONE
#define MPLATFORM_IOS 1
// iOS device
#elif TARGET_OS_MAC
// Other kinds of Mac OS
#else
#error "Неизвестная платформа Apple"
#endif
#else
#error "Неизвестная платформа!"
#endif

#ifdef MEXPORT
// Exports
#ifdef _MSC_VER
#define MAPI __declspec(dllexport)
#else
#define MAPI __attribute__((visibility("default")))
#endif
#else
// Imports
#ifdef _MSC_VER
#define MAPI __declspec(dllimport)
#else
#define MAPI
#endif
#endif

#ifdef _DEBUG
#define MOON_DEBUG
#else
#define MOON_RELEASE
#endif

#define MCLAMP(value, min, max) ((value <= min) ? min : (value >= max) ? max : value)

// Встраивание
#ifdef _MSC_VER
#define MINLINE __forceinline
#define MNOINLINE __declspec(noinline)
#else
#define MINLINE static inline
#define MNOINLINE
#endif

constexpr u64 GIBIBYTES(u64 amount) { return amount * 1024 * 1024 * 1024; } // Получает количество байтов из количества гибибайтов (GiB) (1024*1024*1024)
constexpr u64 MEBIBYTES(u64 amount) { return amount * 1024 * 1024;        } // Получает количество байтов из количества мебибайтов (MiB) (1024*1024)
constexpr u64 KIBIBYTES(u64 amount) { return amount * 1024;               } // Получает количество байтов из количества кибибайтов (KiB) (1024)

constexpr u64 GIGABYTES(u64 amount) { return amount * 1000 * 1000 * 1000; } // Получает количество байтов из количества гигабайт   (GB) (1000*1000*1000)
constexpr u64 MEGABYTES(u64 amount) { return amount * 1000 * 1000;        } // Получает количество байтов из количества мегабайт   (MB) (1000*1000)
constexpr u64 KILOBYTES(u64 amount) { return amount * 1000;               } // Получает количество байтов из количества килобайт   (KB) (1000)

#define VARIABLE_TO_STRING(Variable) (void(Variable),#Variable)      // Проверяет существует ли переменная, если да, то преобразует в строку.
#define TYPE_TO_STRING(Type) (void(sizeof(Type)),#Type)              // Проверяет существует ли тип, если да, то преобразует в строку.

//ЗАДАЧА: возможно здесь этому не место
/// @brief Диапазон, обычной памяти
template<typename T>
struct sRange {
    T offset; // Смещение в байтах
    T size;   // Размер в байтах.

    constexpr sRange() : offset(), size() {}
    constexpr sRange(T offset, T size) : offset(offset), size(size) {}
    constexpr sRange(T offset, T size, T granularity) : offset(GetAligned(offset, granularity)), size(GetAligned(size, granularity)) {}

    static MINLINE T GetAligned(T operand, T granularity) {
        return ((operand + (granularity - 1)) & ~(granularity - 1));
    }

    static MINLINE sRange GetAlignedRange(T offset, T size, T granularity) {
        return sRange{GetAligned(offset, granularity), GetAligned(size, granularity)};
    }
};

using Range   = sRange<u64>;
using Range32 = sRange<i32>;

#define MMIN(x, y) (x < y ? x : y)
#define MMAX(x, y) (x > y ? x : y)

#define NON_COPYABLE(ClassName)                \
    ClassName(const ClassName&)            = delete; \
    ClassName& operator=(const ClassName&) = delete

#define NON_MOVABLE(ClassName)                  \
    ClassName(ClassName&&)            = delete; \
    ClassName& operator=(ClassName&&) = delete;