#pragma once

#include "resource_structs.h"
#include "core/memory_system.h"
#include "containers/mstring.h"

class MAPI Texture
{
public:
    enum { Default, Diffuse, Specular, Normal, Combined, Cube, Terrain, Max };

    enum Flag {
        HasTransparency = 0x1,  // Указывает, имеет ли текстура прозрачность.
        IsWriteable     = 0x2,  // Указывает, можно ли записать (отобразить) текстуру.
        IsWrapped       = 0x4,  // Указывает, была ли текстура создана с помощью обертки или традиционного создания.
        Depth           = 0x8   // Указывает, что текстура является текстурой глубины.
    };

    char name[TEXTURE_NAME_MAX_LENGTH]; // Имя текстуры.
    u32 id;                             // Уникальный идентификатор текстуры.
    u32 generation;                     // Генерация текстур. Увеличивается каждый раз при перезагрузке данных.
    u32 width;                          // Ширина текстуры.
    u32 height;                         // Высота текстуры.
    u16 ArraySize;                      // Для массивов текстур, сколько есть «слоёв». В противном случае это 1.
    TextureType type;                   // Тип текстуры.
    TextureFlagBits flags;              // Содержит битовые флаги для текстур.
    u8 MipLevels;                       // Счетчик указывающий на количество уровней детализации текстуры
    u8 ChannelCount;                    // Количество каналов в текстуре.
    
    void* data;                         // Необработанные данные текстуры (пиксели).

    constexpr Texture() : name(), id(INVALID::ID), generation(INVALID::ID), width(), height(), ArraySize(1), type(), flags(), MipLevels(1), ChannelCount(), data(nullptr) {}
    constexpr Texture(const TextureConfig& config, u32 id = 0)
    : name(), id(id), generation(INVALID::ID), width(config.width), height(config.height), ArraySize(config.ArraySize), 
      type(config.type), flags(), MipLevels(config.MipLevels), ChannelCount(config.ChannelCount), data(config.data) {
        flags |= config.HasTransparency ? HasTransparency : 0;
        flags |= config.IsWriteable ? IsWriteable : 0;
        // flags |= config.IsWrapped ? IsWrapped : 0;
        flags |= config.Depth ? Depth : 0;
        MString::Copy(name, config.name, TEXTURE_NAME_MAX_LENGTH);
    }
    ~Texture();

    /// @brief 
    void Destroy();
    
    Texture(const Texture& t);
    constexpr Texture(Texture&& t) : name(), id(t.id), generation(t.generation), width(t.width), height(t.height), type(t.type),  
    flags(t.flags), MipLevels(t.MipLevels), ChannelCount(t.ChannelCount), data(t.data) { 
        MString::Copy(this->name, t.name, TEXTURE_NAME_MAX_LENGTH); 
        t.id = t.width = t.height = t.generation = 0;
        t.ArraySize = 0;
        t.ChannelCount = t.flags = 0;
        MString::Zero(t.name);
        t.data = nullptr;
    }

    /// @brief Присваивает(не копирует) данный одной текстуры другой. 
    /// @param t текстура данные которой нужно присвоить
    /// @return 
    Texture& operator= (const Texture& t) = default;
    Texture& operator= (Texture&& t);
    void Create(const char* name, i32 width, i32 height, i32 ChannelCount, TextureFlagBits flags);

    void Create(const TextureConfig& config);
    void Create(const TextureConfig* config) { if (config) Create(*config); }

    void Clear();

    /// @brief Копирует текстуру в новую структуру и возвращает ссылку на нее
    /// @param texture текстура, которую нужно скопировать
    /// @return ссылку на копию текстуры
    Texture& Copy(const Texture& texture);

    /// @brief Задает имя текстуры
    /// @param string строка с именем
    void SetName(const char* string);

    explicit operator bool() const;
    void* operator new(u64 size);
    void* operator new[](u64 size);
    void operator delete(void* ptr, u64 size);
    void operator delete[](void* ptr, u64 size);
};
