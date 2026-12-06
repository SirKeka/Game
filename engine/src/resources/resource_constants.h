#pragma once
#include "defines.h"

/// @brief Максимальная длина имени геометрии.
constexpr u32 STACK_NAME_MAX_LENGTH = 256;

// Максимальное количество одновременно загружаемых геометрий
// ЗАДАЧА: сделать настраиваемым
constexpr u32 VULKAN_MAX_GEOMETRY_COUNT = 4096;

/// @brief Максимальная длина имени материала.
constexpr u32 MATERIAL_NAME_MAX_LENGTH = 256;