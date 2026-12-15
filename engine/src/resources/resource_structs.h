#pragma once
#include "resource_constants.h"
#include "containers/darray.h"
#include "containers/hashed_fixed_string.h"
#include "math/extents.h"
#include "math/matrix4d.h"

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
    Uninitialized,      // создано, но ничего больше.

    Created,
    Initialized,        // Конфигурация проанализирована, настройка иерархии еще не загружена.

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
    Ready,              // Полностью загружен, валиден, готов к рендеру/использованию
    In_Use,             // Готов и сейчас активен (на него есть ссылки)

    // --- Актуальность ---
    Stale,              // Файл на диске изменился (hot-reload), данные устарели
    Reloading,          // Перезагружается из-за изменения исходника
    Dirty,              // Данные изменены в рантайме и не сохранены на диск

    // --- Выгрузка из памяти ---
    Dropping,           // На него пропали ссылки, помечен на выгрузку
    Evicting,           // Принудительно выгружается (нехватка VRAM/RAM)
    Unloading,          // В процессе выгрузки, не готово к воспроизведению.
    Unloaded,           // Выгружен из памяти; метаданные остались, можно грузить снова

    // --- Ошибки ---
    Failed,             // Загрузка/обработка завершились ошибкой
    Corrupted,          // Файл повреждён (битые данные, неверный формат)
    Unsupported,        // Формат или тип ассета не поддерживается
    Timeout,            // Операция превысила время ожидания
    Access_Denied,      // Нет прав доступа к файлу ассета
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

/// @brief Отображает uniform на текстурную карту/карты при получении ресурсов экземпляра.  
struct ShaderInstanceUniformTextureConfig {
    /// @brief Местоположение uniform для отображения.  
    u16 UniformLocation;
    /// @brief Количество текстурных карт, привязанных к uniform.  
    u32 TextureMapCount;
    /// @brief Массив указателей на текстурные карты, которые должны быть отображены на uniform.  
    struct TextureMap** TextureMaps;
};

/// @brief Представляет конфигурацию ресурсов текстурных карт и отображений на uniform, необходимых для данных шейдера на уровне экземпляра.  
struct ShaderInstanceResourceConfig {
    /// @brief Количество конфигураций uniform.  
    u32 UniformConfigCount;
    /// @brief Массив конфигураций uniform.
    ShaderInstanceUniformTextureConfig* UniformConfigs;
};

namespace PrimitiveTopology
{
    enum Type {
        // Тип топологии не определен. Недопустимо для создания шейдера.
        None = 0x00,
        // Список треугольников. По умолчанию, если ничего не определено.
        TriangleList = 0x01,
        TriangleStrip = 0x02,
        TriangleFan = 0x04,
        LineList = 0x08,
        LineStrip = 0x10,
        PointList = 0x20,
        MAX = PointList << 1
    };
} // namespace e

/// @brief Определяет режим отсечения граней во время рендеринга.
enum class FaceCullMode : u8 
{
    None = 0x0,         // Грани не отсеиваются.
    Front = 0x1,        // Отсеиваются только передние грани.
    Back = 0x2,         // Отсеиваются только задние грани.
    FrontAndBack = 0x3  // Отсеиваются как передние, так и задние грани.
};

using ShaderFlagBits = u32;

/// @brief Стадии шейдера, доступные в системе.
enum class ShaderStage : u8 
{
    Vertex   = 0x00000001,
    Geometry = 0x00000002,
    Fragment = 0x00000004,
    Compute  = 0x00000008
};

/// @brief Конфигурация этапа шейдера, например вершина или фрагмент.
struct ShaderStageConfig
{
    MString name;
    MString filename;
    MString source;
    ShaderStage stage;
};

/// @brief Доступные виды униформы.
enum class ShaderUniformType : u8 
{
    Float32, Float32_2, Float32_3, Float32_4,
    Int8, UInt8, Int16, UInt16, Int32, UInt32,
    Matrix4,
    Sampler1D, Sampler2D, Sampler3D, SamplerCube, Sampler1DArray, Sampler2DArray, SamplerCubeArray,
    Custom = 255
};

/// @brief Определяет область шейдера, которая указывает, как часто он обновляется.
enum class ShaderScope : u8 
{
    Global,   // Глобальная область шейдера, обычно обновляется один раз для каждого кадра.
    Instance, // Область действия шейдера экземпляра, обычно обновляемая «для каждого экземпляра» шейдера.
    Local     // Область действия локального шейдера, обычно обновляется для каждого объекта.
};

/// @brief Представляет один атрибут вершины шейдера.
struct ShaderAttribute {
    MString name;               // Имя атрибута.
    u32 size;                   // Размер атрибута в байтах.
    
    /// @brief Доступные типы атрибутов.
    enum Type : u8 {
        Float32, Float32_2, Float32_3, Float32_4, Matrix4, Int8, UInt8, Int16, UInt16, Int32, UInt32
    } type;   // Тип атрибута.
    constexpr ShaderAttribute(MString& name, u32 size, Type type) : name((MString&&)name), size(size), type(type) {}
};

/// @brief Конфигурация атрибута.
struct ShaderAttributeConfig {
    MString name;               // Имя атрибута.
    u8 size;                    // Размер атрибута.
    ShaderAttribute::Type type; // Тип атрибута.
};

/// @brief Конфигурация униформы.
struct ShaderUniformConfig {
    MString name;           // Название униформы.
    u32 location;           // Расположение униформы.
    u32 ArrayLength;        // Длина массива, если параметр uniform является массивом.
    u16 size;               // Размер униформы. Если используется массив, это размер для каждого элемента.
    ShaderUniformType type; // Тип униформы.
    ShaderScope scope;      // Область применения униформы.
};

/// @brief Представляет текущее состояние данного шейдера.
enum class ShaderState {
    NotCreated,     // Шейдер еще не прошел процесс создания и непригоден для использования.
    Uninitialized,  // Шейдер прошел процесс создания, но не инициализации. Это непригодно для использования.
    Initialized     // Шейдер создан, инициализирован и готов к использованию.
};

///@brief Представляет одну запись во внутреннем универсальном массиве.
struct ShaderUniform {
    u64 offset;             // Смещение в байтах от начала универсального набора (глобальное/экземплярное/локальное).
    u32 ArrayLength;        // Длина массива, если он равен единице; в противном случае — 0.
    u16 index;              // Индекс во внутренний универсальный массив.
    u16 location;           // Местоположение, которое будет использоваться для поиска. Обычно совпадает с индексом, за исключением сэмплеров, которые используются для поиска индекса текстуры во внутреннем массиве в заданной области (глобальный/экземпляр).
    u16 size;               // Размер униформы или 0 для сэмплеров.
    u8  SetIndex;           // Индекс набора дескрипторов, которому принадлежит униформа (0 = глобальный, 1 = экземпляр, INVALID::ID = локальный).
    ShaderScope scope;      // Область применения униформы.
    ShaderUniformType type; // Тип униформы.
};

/// @brief Материал, который отображает различные свойства поверхности в окружающем мире, 
/// такие как текстура, цвет, шероховатость, блеск и многое другое.
struct Material {
    enum Type : u8 {
        // Invalid.
        Unknown = 0,
        Phong = 1,
        PBR = 2,
        UI = 3,
        Terrain = 4,
        Custom = 99
    };

    struct ConfigProp {
        MString name;
        ShaderUniformType type;
        u32 size;
        // FIXME: Это кажется колоссальной тратой памяти... может быть, union или что-то получше?
        FVec4 ValueV4;
        FVec3 ValueV3;
        FVec2 ValueV2;
        f32 ValueF32;
        u32 ValueU32;
        u16 ValueU16;
        u8 ValueU8;
        i32 ValueI32;
        i16 ValueI16;
        i8 ValueI8;
        Matrix4D ValueMatrix4D;
    };

    struct Map {
        MString name;
        MString TextureName;
        TextureFilterMode FilterMin;
        TextureFilterMode FilterMag;
        TextureRepeat RepeatU;
        TextureRepeat RepeatV;
        TextureRepeat RepeatW;

        constexpr Map() : name(), TextureName(), FilterMin(), FilterMag(), RepeatU(), RepeatV(), RepeatW() {}
        // Установите разумные значения по умолчанию для старых типов материалов.
        constexpr Map(const char *name, Substring TextureName) : name(name), TextureName(TextureName), FilterMin(TextureFilterMode::Linear), FilterMag(FilterMin), RepeatU(TextureRepeat::Repeat), RepeatV(RepeatU), RepeatW(RepeatU) {}
    };

    struct PhongProperties {
        /// @brief Рассеянный цвет.
        FVec4 DiffuseColour;

        FVec3 padding;
        /// @brief Блеск материала определяет, насколько концентрированным будет зеркальное освещение.
        f32 specular;
    };

    struct UiProperties {
        /// @brief Рассеянный цвет.
        FVec4 DiffuseColour;
    };

    struct TerrainProperties {
        PhongProperties materials[4];
        FVec3 padding;
        i32 NumMaterials;
        FVec4 padding2;
    };

    HashedFixedString<STACK_NAME_MAX_LENGTH> name; // Имя материала.
    DArray<TextureMap> maps;             // Массив текстурных карт.
    u32 id {INVALID::ID};                // Идентификатор материала.
    u32 generation;                      // Генерация(поколение) материала. Увеличивается каждый раз при изменении материала.
    u32 InternalId;                      // Внутренний идентификатор материала. Используется бэкэндом рендерера для сопоставления с внутренними ресурсами.

    u32 PropertyStructSize;              // Размер структуры свойств.
    void *properties;                    // Массив структур свойств материала, который зависит от типа материала. например, MaterialPhongProperties

    Texture* IrradianceTexture;         // Явно заданная текстура освещенности для этого материала. Должна использоваться только в ограниченных случаях. В идеале, её следует задавать через менеджер материалов сцены.
    
    // vec4 DiffuseColour;               // Рассеянный цвет.
    // f32 specular;                     // Блеск материала определяет, насколько концентрировано зеркальное освещение.
    
    Type type;                           // Тип материала.
    u32 ShaderID;

    /// @brief Синхронизируется с текущим номером кадра рендерера, когда материал был применен к этому кадру.
    u64 RenderFrameNumber;
    u64 RenderDrawIndex;

    void* operator new(u64 size);
    void operator delete(void* ptr, u64 size);
};

struct MaterialConfig {
    u8 version;
    MString name;
    Material::Type type;
    MString ShaderName;
    DArray<Material::ConfigProp> properties;
    DArray<Material::Map> maps;
    /// @brief Указывает, следует ли автоматически освобождать материал, если на него не осталось никаких ссылок.
    bool AutoRelease;

    void Clear() { version = 0; name.Clear(), type = Material::Type::Unknown; ShaderName.Clear(); properties.Clear(); maps.Clear(); AutoRelease = 0; }
    void Destroy() { version = 0; name.Destroy(), type = Material::Type::Unknown; ShaderName.Destroy(), properties.Destroy(); maps.Destroy(); AutoRelease = 0; }
};

enum class SceneNodeAttachmentType {
    Unknown,
    Static_Mesh,
    Terrain,
    Skybox,
    Directional_Light,
    Point_Light
};

// Привязка статической сетки.
struct SceneNodeAttachmentStaticMesh {
    MString ResourceName;
};

// Привязка к ландшафту.
struct SceneNodeAttachmentTerrain {
    MString name;
    MString ResourceName;
};

// Привязка к скайбоксу.
struct SceneNodeAttachmentSkybox {
    MString CubemapName;
};

// Привязка направленного источника света
struct SceneNodeAttachmentDirectionalLight {
    FVec4 colour;
    FVec4 direction;
    f32 shadow_distance;
    f32 shadow_fade_distance;
    f32 shadow_split_mult;
};

struct SceneNodeAttachmentPointLight {
    FVec4 colour;
    FVec4 position;
    f32 ConstantF;
    f32 linear;
    f32 quadratic;
};

struct SceneNodeAttachmentConfig {
    SceneNodeAttachmentType type;
    void* AttachmentData;
};

struct SceneXformConfig {
    FVec3 position;
    Quaternion rotation;
    FVec3 scale;
};

struct SceneNodeConfig {
    MString name;

    // Указатель на конфигурацию (если она существует), в противном случае — 0
    SceneXformConfig* xform;
    DArray<SceneNodeAttachmentConfig> attachments;
    DArray<SceneNodeConfig> children;
};

struct SceneConfig {
    u32 version;
    MString name;
    MString description;
    MString ResourceName;
    MString ResourceFullPath;

    DArray<SceneNodeConfig> nodes;

    void* operator new(u64 size);
    void operator delete(void* ptr, u64 size);
};