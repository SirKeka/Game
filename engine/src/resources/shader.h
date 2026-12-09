/// @file shader.h
/// @author 
/// @brief Класс шейдера. Отвечает за правильную отрисовку геометрии.
/// @version 1.0
/// @date 2024-05-18 
/// @copyright 
#pragma once

#include "resource_structs.h"
#include "containers/hashtable.hpp"

struct ShaderConfig;
     
/// @brief Представляет шейдер во внешнем интерфейсе.
struct MAPI Shader {
    enum Flags {
        None         = 0x0,
        DepthTest    = 0x1,
        DepthWrite   = 0x2,
        Wireframe    = 0x4,
        StencilTest  = 0x8,
        StencilWrite = 0x10,
        
    };

    u32 id;                                       // Идентификатор шейдера
    ShaderFlagBits flags;                         // 
    MString name;                                 // Имя шейдера
    DArray<struct TextureMap*> GlobalTextureMaps; // Массив глобальных указателей текстурных карт.
    DArray<ShaderUniform> uniforms;               // Массив униформы в этом шейдере.
    DArray<ShaderAttribute> attributes;           // Массив атрибутов.
    struct VulkanShader* ShaderData;              // Указатель для хранения конкретных данных API средства рендеринга. Рендерер несет ответственность за создание и уничтожение этого.
    void* HashtableBlock;                         // Блок памяти, используемый единой хеш-таблицей.
    HashTable<u16> UniformLookup;                 // Хэш-таблица для хранения единого индекса/местоположений по имени.

    u64 RequiredUboAlignment;                     // Количество байтов, необходимое для выравнивания UBO. Это используется вместе с размером UBO для определения конечного шага, то есть того, насколько UBO располагаются в буфере. Например, требуемое выравнивание 256 означает, что шаг должен быть кратен 256 (верно для некоторых карт nVidia).
    u64 GlobalUboSize;                            // Фактический размер объекта глобального универсального буфера.
    u64 GlobalUboStride;                          // Шаг объекта глобального универсального буфера.
    u64 GlobalUboOffset;                          // Смещение в байтах для глобального UBO от начала универсального буфера.
    u64 UboSize;                                  // Фактический размер объекта универсального буфера экземпляра.
    u64 UboStride;                                // Шаг объекта универсального буфера экземпляра.
    u64 LocalUboOffset;;                          //
    u64 LocalUboSize;                             // 
    u64 LocalUboStride;                           // 
    u64 RenderFrameNumber;                        // Используется для обеспечения того, чтобы глобальные переменные шейдера обновлялись только один раз за кадр.
    u32 TopologyTypes;                            // Типы топологий, используемые шейдером и его конвейером. См. PrimitiveTopologyType.
    u32 BoundInstanceID;                          // Идентификатор привязанного в данный момент экземпляра.
    u32 BoundUboOffset;                           // Смещение ubo текущего привязанного экземпляра.
    u8 InstanceTextureCount;                      // Количество экземпляров текстур.
    ShaderScope BoundScope;                       //       
    ShaderState state;                            // Внутреннее состояние шейдера.
    u16 AttributeStride;                          // Размер всех атрибутов вместе взятых, то есть размер вершины.

    u8 GlobalUniformCount;                        // Количество униформ, не относящихся к выборке, в глобальном масштабе.
    u8 GlobalUniformSamplerCount;                 // Количество глобальных униформ с сэмплерами.
    DArray<u32> GlobalSamplerIndices;             // Сохраняет единообразные индексы глобальных сэмплеров для быстрого поиска.
    
    u8 InstanceUniformCount;                      // Количество экземпляров, не являющихся образцами, в униформе.
    u8 InstanceUniformSamplerCount;               // Количество униформ сэмплера экземпляров.
    DArray<u32> InstanceSamplerIndices;           // Сохраняет единообразные индексы экземпляров сэмплеров для быстрого поиска.

    u8 LocalUniformCount;                         // Количество местных лиц, не участвовавших в отборе проб, в униформе.
    u8 ShaderStageCount;
    ShaderStageConfig* StageConfigs;
    u8 DrawIndex;                                 // Используется для обеспечения обновления глобальных переменных шейдера только один раз за отрисовку.
    bool IsWireframe;                             // Указывает, помечен ли шейдер в данный момент для использования каркасного режима.

#ifdef _DEBUG
    u32* ModuleWatchIDs;
#endif

    constexpr Shader() { MemorySystem::ZeroMem(this, sizeof(Shader)); }
    Shader(u32 id, ShaderConfig& config);
    ~Shader();

    /// @brief Создает новый шейдер.
    /// @param id идентификатор шейдера.
    /// @param config конфигурация на основе которой будет создан шейдер.
    /// @return true в случае успеха, иначе false.
    bool Create(u32 id, ShaderConfig& config);
    
    /// @brief Добавляет новый атрибут вершины. Должно быть сделано после инициализации шейдера.
    /// @param config конфигурация атрибута.
    /// @return True в случае успеха; в противном случае ложь.
    bool AddAttribute(ShaderAttributeConfig& config);
    
    /// @brief Добавляет в шейдер новую униформу.
    /// @param config конфигурация униформы.
    /// @return True в случае успеха; в противном случае ложь.
    bool AddUniform(const ShaderUniformConfig& config);
    
    /// @brief Связывает глобальные ресурсы для использования и обновления.
    /// @return true в случае успеха, иначе false.
    bool BindGlobals();

    ShaderUniform& GetUniform(u16 location) { return uniforms[location]; }
    ShaderUniform* GetUniform(const char* name);

    /// @brief Перезагружает указанный шейдер.
    /// @return Возвращает true при успешном выполнении, иначе — false.
    bool Reload();

    /// @brief 
    /// @param WireframeEnabled 
    /// @return 
    bool SetWireframe(bool WireframeEnabled);
    
    /// @brief Возвращает местоположение униформы с заданным именем, если она найдена.
    /// @param UniformName название формы, которую нужно найти.
    /// @return Если найдено, укажите местоположение в формате Uniform; в противном случае — INVALID::U16ID.
    u16  UniformLocation(const char* UniformName);
    void Destroy();
private:
    /// @brief Добавляет образец текстуры в шейдер. Должно быть сделано после инициализации шейдера.
    /// @param config конфигурация униформы.
    /// @return True в случае успеха; в противном случае ложь.
    bool AddSampler(const ShaderUniformConfig& config);
    bool UniformAdd(const ShaderUniformConfig& config, u32 location);
    bool UniformNameValid(const MString& UniformName);

    friend class ShaderSystem;
};

/// @brief Конфигурация шейдера. Обычно создается и уничтожается загрузчиком
/// ресурсов шейдера и задается свойствами, найденными в файле ресурсов .shadercfg.
struct ShaderConfig 
{
    MString name;                              // Имя создаваемого шейдера.
    DArray<ShaderAttributeConfig> attributes;  // Коллекция атрибутов.
    DArray<ShaderUniformConfig> uniforms;      // Коллекция униформы.
    DArray<ShaderStageConfig> StageConfigs;    // Набор конфигураций этапов. ПРИМЕЧАНИЕ: инициализируется, как только известен счет.
    u32 TopologyTypes{1};                      // Типы топологии для конвейера шейдера. См. PrimitiveTopologyType. По умолчанию "triangle list", если не указано иное.
    ShaderFlagBits flags{};                    // Флаги, установленные для этого шейдера.
    u32 MaxInstances{1};                       // Максимально допустимое количество экземпляров. ПРИМЕЧАНИЕ: Это напрямую влияет на количество доступных ресурсов.
    FaceCullMode CullMode = FaceCullMode::Back;// Режим отбраковки лица, который будет использоваться. По умолчанию BACK, если не указано иное.

    void Clear();
    void* operator new(u64 size) { return MemorySystem::Allocate(size, Memory::Resource); }
    void operator delete(void* ptr, u64 size) { MemorySystem::Free(ptr, size, Memory::Resource); }
};