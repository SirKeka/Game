#pragma once

#include "defines.h"
#include "core/handle.h"
#include "math/vector3d_fwd.h"
#include "math/quaternion.h"

class Quaternion;
struct Identifier;

struct XformSystemConfig 
{
    u32 InitialSlotCount; // Начальное количество слотов, выделяемых для xforms при запуске.
};

struct XformDesc 
{
    FVec3 position { 0.F, 0.F, 0.F };
    Quaternion rotation { 1.F, 1.F, 1.F, 1.F };
    FVec3 scale { 1.F, 1.F, 1.F };
};

class XformSystem
{
public:
    NON_COPYABLE(XformSystem); 

    constexpr XformSystem(XformSystemConfig& config);
    ~XformSystem() { Shutdown(); }

    // static bool Initialize(u64* MemoryRequirement, void* memory, XformSystemConfig& config);
    void Shutdown();

    static bool Update(void* state, struct FrameData& rFrameData);

    /// @brief Создает и возвращает новый объект преобразования (xform), 
    /// используя нулевой вектор для позиции, единичный кватернион для вращения 
    /// и вектор из единиц для масштабирования. Родительский объект отсутствует 
    /// (null). По умолчанию помечен как «грязный» (dirty).
    /// @return Дескриптор (handle) нового объекта преобразования.
    MAPI Handle XformCreate();
    
    /// @brief Создает объект преобразования (xform) на основе заданной позиции.
    /// Использует нулевое вращение и единичный масштаб.
    /// @param position позиция, которая будет использована.
    /// @return дескриптор (handle) нового объекта преобразования.
    MAPI Handle XformCreate(const FVec3& position);

    /// @brief Создаёт xform на основе заданных положения, вращения и масштаба.
    /// @param position используемая позиция, по умолчанию используется нулевой вектор для позиции
    /// @param rotation используемый поворот, по умолчанию используется единичный кватернион для вращения
    /// @param scale используемый масштаб, по умолчанию используется единичный вектор для масштабирования
    /// @return дескриптор нового преобразования (xform).
    MAPI Handle XformCreate(const FVec3& position, const Quaternion& rotation, const FVec3& scale);

    /// @brief 
    /// @param desc 
    /// @return 
    MAPI Handle XformCreate(const XformDesc& desc);

    /// @brief Создает преобразование (xform) на основе заданного вращения.
    /// Использует нулевую позицию и единичный масштаб.
    /// @param rotation вращение, которое необходимо использовать.
    /// @return дескриптор нового преобразования.
    // MAPI Handle XformCreate(const Quaternion& rotation);

    /// @brief Создает объект преобразования (xform) на основе заданных позиции и поворота.
    /// Использует единичный масштаб.
    /// @param position Позиция, которая будет использована.
    /// @param rotation Поворот, который будет использован.
    /// @return Дескриптор нового объекта преобразования.
    // MAPI Handle XformCreate(const FVec3& position, const Quaternion& rotation);

    /// @brief Создает преобразование (xform) на основе предоставленной матрицы.
    /// @param m матрица, из которой выполняется извлечение преобразования (путем ее разложения).
    /// @return дескриптор нового преобразования (xform).
    MAPI Handle XformCreate(const Matrix4D& m);

    /// @brief Удаляет преобразование (xform), связанное с указанным дескриптором, и освобождает сам дескриптор.
    /// @param t принимает указатель на дескриптор удаляемого преобразования. После выполнения операции дескриптор становится недействительным.
    MAPI void XformDestroy(Handle& t) { HandleDestroy(t); }

    /// @brief Возвращает позицию указанного объекта преобразования (xform).
    /// @param t дескриптор объекта, позицию которого нужно получить.
    /// @return копия позиции.
    MAPI FVec3 GetPosition(Handle t);

    /// @brief Устанавливает позицию указанного объекта преобразования (xform).
    /// @param t дескриптор объекта преобразования, который нужно обновить.
    /// @param position позиция, которую необходимо установить.
    MAPI void SetPosition(Handle t, const FVec3& position);

    /// @brief Применяет перенос (трансляцию) к заданному преобразованию (xform). Это не то же самое, что установка значения.
    /// @param t дескриптор (ссылка) на преобразующий объект, который нужно обновить.
    /// @param translation перенос, который необходимо применить.
    MAPI void Translate(Handle t, const FVec3& translation);

    /// @brief Возвращает поворот для указанного объекта преобразования (xform).
    /// @param t Дескриптор объекта, поворот которого нужно получить.
    /// @return Копия значения поворота.
    MAPI Quaternion GetRotation(Handle t);
    
    /// @brief Устанавливает поворот для указанного объекта преобразования (xform).
    /// @param t Дескриптор объекта преобразования, который требуется обновить.
    /// @param rotation Значение поворота, которое нужно установить.
    MAPI void SetRtation(Handle t, const Quaternion& rotation);

    /// @brief Применяет поворот к заданному преобразованию (xform). Это не то же самое, что установка значения.
    /// @param t дескриптор преобразуемого объекта.
    /// @param rotation Поворот, который необходимо применить.
    MAPI void Rotate(Handle t, const Quaternion& rotation);

    /// @brief Возвращает масштаб для указанного преобразования (xform).
    /// @param t Дескриптор, масштаб которого нужно получить.
    /// @return Копия масштаба.
    MAPI FVec3 GetScale(Handle t);

    /// @brief Устанавливает масштаб для указанного преобразования (xform).
    /// @param t Дескриптор преобразования, которое нужно обновить.
    /// @param scale Масштаб, который необходимо установить.
    MAPI void SetScale(Handle t, const FVec3& scale);



// Здесь мы используем SOA, чтобы сгруппировать схожие данные.
private:
    /// @brief Кэшированные локальные матрицы в пространстве мира, индексированные по дескриптору (handle).
    Matrix4D* LocalMatrices;

    /// @brief Кэшированные мировые матрицы, индексированные по дескриптору.
    Matrix4D* WorldMatrices;

    /// @brief Положения в пространстве мира, индексированные по дескриптору.
    FVec3* positions;

    /// @brief Вращения в пространстве мира, индексированные по дескриптору.
    Quaternion* rotations;

    /// @brief Масштабы в пространстве мира, индексированные по дескриптору.
    FVec3* scales;

    /// @brief Глобально уникальный идентификатор, используемый для проверки дескрипторов на соответствие преобразованию (xform), для которого они были созданы. Индексируется по дескриптору.
    Identifier* ids;

    /// @brief Список идентификаторов дескрипторов, соответствующих измененным («грязным») локальным преобразованиям.
    u32* LocalDirtyHandles;
    u32  LocalDirtyCount;

    /// @brief Количество доступных (выделенных) слотов (это НЕ объем выделенной памяти в байтах!).
    u32 allocated;

    void EnsureAllocated(u32 SlotCount);
    void DirtyListReset();
    void DirtyListAdd(Handle t);
    Handle HandleCreate();
    void HandleDestroy(Handle& t);
    // Выполняет проверку самого дескриптора, а также сопоставляет его с преобразованием (xform), находящимся в позиции, соответствующей индексу дескриптора.
    bool validate_handle(Handle handle);
};
