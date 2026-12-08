#pragma once
#include "resource_constants.h"
#include "containers/hashed_fixed_string.h"
#include "math/extents.h"

struct Material;

/// @brief Структура хранящая данные для геометрии
/// @param u32_id Идентификатор геометрии
/// @param u16_generation Идентификатор геометрии
/// @param FVec3_center Центр геометрии в локальных координатах.
/// @param Extents3D_extents Протяженность геометрии в локальных координатах.
/// @param u32_VertexCount Количество вершин данной герметрии
/// @param u32_VertexElementSize Размер каждой вершины.
/// @param void*_vertices Данные вершин
/// @param u64_VertexBufferOffset Смещение от начала буфера вершин.
/// @param u32_IndexCount Количество вершин в данной геометрии
/// @param u32_IndexElementSize Размер одной вершины
/// @param void*_indices Данные вершин
/// @param u64_IndexBufferOffset Смещение от начала буфера индексов.
/// @param char_name[] Имя геометрии
/// @param Material*_material Указатель на материал геометрии
struct Geometry {
    u32 id                              {}; // Идентификатор геометрии
    u16 generation        {INVALID::U16ID}; // Генерация геометрии. Увеличивается каждый раз при изменении геометрии.
    FVec3 center                        {}; // Центр геометрии в локальных координатах.
    Extents3D extents                   {}; // Протяженность геометрии в локальных координатах.

    u32 VertexCount                     {}; // Количество вершин данной герметрии
    u32 VertexElementSize               {}; // Размер каждой вершины.
    void* vertices               {nullptr}; // Данные вершин
    u64 VertexBufferOffset{INVALID::U64ID}; // Смещение от начала буфера вершин.

    u32 IndexCount                      {}; // Количество вершин в данной геометрии
    u32 IndexElementSize                {}; // Размер одной вершины
    void* indices                {nullptr}; // Данные вершин
    u64 IndexBufferOffset {INVALID::U64ID}; // Смещение от начала буфера индексов.

    HashedFixedString<STACK_NAME_MAX_LENGTH> name{};
    Material* material{nullptr};

    Geometry() = default;
    constexpr Geometry(const char* name) : name({ .size = MString::Length(name), .data = name }) { }

    void* operator new[](u64 size) { return MemorySystem::Allocate(size, Memory::Array); }
    void operator delete[](void* ptr, u64 size) { MemorySystem::Free(ptr, size, Memory::Array); }
};

/// @brief Представляет конфигурацию геометрии.
/// @param u32_VertexSize размер каждой вершины.
/// @param u32_VertexCount количество вершин.
/// @param void*_vertices массив вершин.
/// @param u32_IndexSize размер каждого индекса.
/// @param u32_IndexCount количество индексов.
/// @param void*_indices массив индексов.
/// @param char_name[] имя геометрии.
/// @param char_MaterialName[] имя материала, используемого геометрией.
/// @param FVec3_center 
/// @param FVec3_MinExtents 
/// @param FVec3_MaxExtents 
struct MAPI GeometryConfig {
    u32 VertexSize{};
    u32 VertexCount{};
    void* vertices{};
    u32 IndexSize{};
    u32 IndexCount{};
    u32* indices{};
    char name[STACK_NAME_MAX_LENGTH]{};
    char MaterialName[STACK_NAME_MAX_LENGTH]{};

    FVec3 center{};
    FVec3 MinExtents{};
    FVec3 MaxExtents{};

    /// @brief Освобождает ресурсы, имеющиеся в указанной конфигурации.
    /// @param config ссылка на конфигурацию, которую нужно удалить.
    void Dispose();

    /// @brief Копирует имя и название материала.
    /// @param name имя геометрии.
    /// @param MaterialName имя материала, который используется геометрией.
    void CopyNames(const char *name, const char *MaterialName);

    void* operator new(u64 size) { return MemorySystem::Allocate(size, Memory::Unknown); }
    void operator delete(void* ptr, u64 size) { MemorySystem::Free(ptr, size, Memory::Unknown); }
};
