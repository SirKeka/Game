#pragma once


#include "containers/mstring.h"
#include "math/vector4d_fwd.h"

/// @brief Направленный свет, обычно используемый для имитации солнечного/лунного света.
struct DirectionalLight {
    /// @brief Имя направленного света.
    MString name;
    /// @brief Порядковый номер состояния освещения, увеличивающийся при каждом изменении. Может использоваться для определения того, когда требуется повторная загрузка шейдера.
    u32 generation;
    /// @brief Данные шейдера направленного света.
    struct Data {
        /// @brief Цвет света.
        FVec4 colour;
        /// @brief Направление света. Компонент w игнорируется.
        FVec4 direction;

        f32 ShadowDistance;
        f32 ShadowFadeDistance;
        f32 ShadowSplitMult;
    } data;
    /// @brief Отладочные данные, назначенные источнику света.
    void* DebugData;
    MAPI void* operator new(u64 size);
    MAPI void operator delete(void* ptr, u64 size);
};

/// @brief Точечный источник света, наиболее распространенный источник света, который исходит из заданной точки.
struct PointLight {
    /// @brief Имя источника света.
    MString name;
    /// @brief Версия источника света, увеличивающаяся при каждом обновлении. Может использоваться для определения того, когда требуется загрузка данных в шейдер.
    u32 generation;
    /// @brief Данные шейдера для точечного источника света.
    struct Data {
        /// @brief Цвет света.
        FVec4 colour;
        /// @brief Положение света в мире. Компонент w игнорируется.
        FVec4 position;
        /// @brief Обычно 1, убедитесь, что знаменатель никогда не становится меньше 1
        f32 ConstantF;
        /// @brief Уменьшает интенсивность света линейно
        f32 linear;
        /// @brief Заставляет свет падать медленнее на больших расстояниях.
        f32 quadratic;
        /// @brief Дополнительное заполнение используется для выравнивания памяти. Игнорируется.
        f32 padding;
    } data;
    /// @brief Отладочные данные, назначенные источнику света.
    void* DebugData;
};