#pragma once
#include "resource_constants.h"
#include "containers/hashed_fixed_string.h"
#include "math/extents.h"

struct Material;

// ============================================================================
// ResourceState — статусы/состояния жизненного цикла ассетов/ресурсов (текстуры, меши, шейдеры,
// аудио, сцены и т.п.) в игровом движке / ресурс-менеджере.
//
// Типичный переход состояний:
//
//   Unknown -> Discovered -> Queued -> Loading -> Parsing -> Ready
//                                                                  |
//   Ready <-> LoadedGpu(Valid) -> Stale -> Reloading -> Ready      |
//     |                             (изменился файл на диске)      |
//     v                                                            v
//   Evicting -> Unloaded        Failed (любая ошибка) -> RetryQueued
// ============================================================================
enum class ResourceState : u8
{
    // --- Существование ---
    Undefined = 0,      // Статус не инициализирован / ассет неизвестен системе
    Missing,            // Файл ассета отсутствует на диске
    Discovered,         // Ассет найден при сканировании, но ещё не запрошен

    Created,
    Initialized,

    // --- Очередь и загрузка с диска ---
    Queued,             // Запрошен, ждёт своей очереди на загрузку
    Loading,            // Читается с диска (асинхронная операция в процессе)
    Loaded,             // Загружен в оперативную память.
    Parsing,            // Байты прочитаны, идёт декодирование/парсинг формата
                        // (PNG/JPG -> пиксели, FBX/OBJ -> вершины и индексы)

    // --- Подготовка к использованию (CPU/GPU-этап) ---
    Preprocessing,      // Генерация mipmaps, распаковка, ресэмплинг, дупликация
                        // вершин под индексы и т.п.
    Uploading,          // Данные передаются в GPU-память (VRAM)
    Validating,         // Проверка целостности и соответствия схеме/формату

    // --- Готов к использованию ---
    READY,              // Полностью загружен, валиден, готов к рендеру/использованию
    IN_USE,             // Готов и сейчас активен (на него есть ссылки)

    // --- Актуальность ---
    STALE,              // Файл на диске изменился (hot-reload), данные устарели
    RELOADING,          // Перезагружается из-за изменения исходника
    DIRTY,              // Данные изменены в рантайме и не сохранены на диск

    // --- Выгрузка из памяти ---
    DROPPING,           // На него пропали ссылки, помечен на выгрузку
    EVICTING,           // Принудительно выгружается (нехватка VRAM/RAM)
    UNLOADED,           // Выгружен из памяти; метаданные остались, можно грузить снова

    // --- Ошибки ---
    FAILED,             // Загрузка/обработка завершились ошибкой
    CORRUPTED,          // Файл повреждён (битые данные, неверный формат)
    UNSUPPORTED,        // Формат или тип ассета не поддерживается
    TIMEOUT,            // Операция превысила время ожидания
    ACCESS_DENIED,      // Нет прав доступа к файлу ассета
};

namespace PixelFormat {
    enum Value : u8 { 
        Unknown = 0, 
        R8 = 1, 
        RGB8 = 3, 
        RGBA8 = 4
    };
};

struct ImageResourceData {
    PixelFormat::Value format{}; // ChannelCount
    u32 width                {};
    u32 height               {};
    u8* pixels        {nullptr};
    u8 MipLevels             {};

    void* operator new(u64 size);
    void operator delete(void* ptr, u64 size);
};

/// @brief Параметры, используемые при загрузке изображения.
struct ImageResourceParams {
    bool FlipY; // Указывает, следует ли переворачивать изображение по оси Y при загрузке.
};

enum class TextureUse : u8 {
    Unknown     = 0x00,     // Неизвестное применение. Это значение по умолчанию, но его никогда не следует использовать.
    MapDiffuse  = 0x01,     // Текстура используется как диффузная карта.
    MapSpecular = 0x02,     // Текстура используется как карта отражений.
    MapNormal   = 0x03,     // Текстура используется как карта нормалей.
    Cubemap     = 0x04      // Текстура используется как кубическая карта.
};

/// @brief Представляет поддерживаемые режимы фильтрации текстур.
enum class TextureFilterMode : u8 {
    Nearest = 0x0,      // Фильтрация ближайших соседей.
    Linear  = 0x1       // Линейная (т.е. билинейная) фильтрация.
};

enum class TextureRepeat : u8 {
    Repeat         = 0x1,
    MirroredRepeat = 0x2,
    ClampToEdge    = 0x3,
    ClampToBorder  = 0x4
};

/// @brief Представляет различные типы текстур.
enum class TextureType : u8 {
    _2D,        // Стандартная двухмерная текстура.
    _2DArray,   // Двумерная текстура в виде массива.
    Cube,       // Текстура куба, используемая для кубических карт.
    CubeArray,  // Массив кубических текстур, используемый для массивов кубических карт.
    Count,
};

using TextureFlagBits = u8; // Содержит битовые флаги для текстур.

/// @brief Конфигурация текстуры
/// @param (const_char*)name имя текстуры.
/// @param (u32)width ширина текстуры.
/// @param (u32)height высота текстуры.
/// @param (u16)ArraySize Для массивов текстур, сколько есть «слоёв». В противном случае это 1.
/// @param (u8)MipLevels количество уровней детализации.
/// @param (u8)ChannelCount количество каналов в текстуре.
/// @param (TextureType)type тип текстуры.
/// @param (bool)HasTransparency указывает, имеет ли текстура прозрачность.
/// @param (bool)IsWriteable указывает, можно ли записать (отобразить) текстуру.
/// @param (bool)RegisterTexture указывает, должна ли текстура быть зарегистрирована в системе.
/// @param (bool)Depth указывает, что текстура является текстурой глубины.
/// @param (void*)data указатель на данные текстуры.
struct TextureConfig
{
    const char* name{};                 // Имя текстуры.
    u32 width;                          // Ширина текстуры.
    u32 height;                         // Высота текстуры.
    u16 ArraySize{1};                   // Для массивов текстур, сколько есть «слоёв». В противном случае это 1.
    u8 MipLevels{1};                    // Количество уровней детализации.
    u8 ChannelCount;                    // Количество каналов в текстуре.
    TextureType type{TextureType::_2D}; // Тип текстуры.
    bool HasTransparency;               // Указывает, имеет ли текстура прозрачность.
    bool IsWriteable;                   // Указывает, можно ли записать (отобразить) текстуру.
    bool RegisterTexture;               // Указывает, должна ли текстура быть зарегистрирована в системе.
    // bool IsWrapped;                     // Указывает, была ли текстура создана с помощью обертки или традиционного создания.
    bool Depth;                         // Указывает, что текстура является текстурой глубины.
    void* data{};                       // Указатель на данные текстуры.
};

/// @brief Структура, которая отображает текстуру, использование и другие свойства.
struct TextureMap {
    class Texture* texture{};               // Указатель на текстуру.
    u32 InternalID;                         // Идентификатор, используемый для поиска и управления внутренними ресурсами.
    u32 generation;                         // Кэшированное поколение назначенной текстуры. Используется для определения того, когда следует повторно генерировать ресурсы этой текстурной карты при изменении поколения текстуры (например, это может потребоваться при изменении MIP-уровней текстуры).
    u8 MipLevels{1};                        // Кэшированные уровни MIP-карт. Должны соответствовать назначенной текстуре. Всегда должны быть не меньше 1.
    TextureFilterMode FilterMinify;         // Режим фильтрации текстур для минимизации.
    TextureFilterMode FilterMagnify;        // Режим фильтрации текстур для увеличения.
    TextureRepeat RepeatU;                  // Режим повтора по оси U (или X, или S)
    TextureRepeat RepeatV;                  // Режим повтора по оси V (или Y, или T)
    TextureRepeat RepeatW;                  // Режим повтора по оси W (или Z, или U)

    void* operator new(u64 size);
    void operator delete(void* ptr, u64 size);
};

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

    void* operator new[](u64 size);
    void operator delete[](void* ptr, u64 size);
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
};
