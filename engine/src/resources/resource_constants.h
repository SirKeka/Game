#pragma once
#include "defines.h"

/// @brief Максимальная длина имени геометрии.
constexpr u32 STACK_NAME_MAX_LENGTH = 256;

/// @brief Максимальная длина имени текстуры.
constexpr u32 TEXTURE_NAME_MAX_LENGTH = 512;

// Максимальное количество одновременно загружаемых геометрий
// ЗАДАЧА: сделать настраиваемым
constexpr u32 VULKAN_MAX_GEOMETRY_COUNT = 4096;
