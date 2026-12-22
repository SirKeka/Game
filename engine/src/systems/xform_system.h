#pragma once

#include "defines.h"
#include "core/handle.h"
#include "math/vector3d_fwd.h"
#include "math/quaternion.h"
#include "containers/mstring.h"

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

    constexpr XformSystem(XformSystemConfig& config) {
        if (config.InitialSlotCount == 0) {
            // MERROR("Значение XformSystemConfig.InitialSlotCount должно быть больше 0. Установлено значение по умолчанию — 128.");
            config.InitialSlotCount = 128;
        }

        EnsureAllocated(config.InitialSlotCount);

        // Аннулировать все идентификаторы.
        for (u32 i = 0; i < config.InitialSlotCount; ++i) {
            ids[i].UniqueID = INVALID::U64ID;
        }

        DirtyListReset();
    }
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
    MAPI void SetRotation(Handle t, const Quaternion& rotation);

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

    /// @brief Применяет масштабирование к указанному преобразованию (xform). Это не то же самое, что установка значения.
    /// @param t Дескриптор обновляемого преобразования.
    /// @param scale Масштаб, который необходимо применить.
    MAPI void Scale(Handle t, const FVec3& scale);
    
    /// @brief Устанавливает положение и поворот для указанного преобразования.
    /// @param t Дескриптор обновляемого преобразования.
    /// @param position Положение, которое необходимо установить.
    /// @param rotation Поворот, который необходимо установить.
    MAPI void SetPositionRotation(Handle t, const FVec3& position, const Quaternion& rotation);
    
    /// @brief Устанавливает положение, поворот и масштаб для указанного преобразования.
    /// @param t Дескриптор обновляемого преобразования.
    /// @param position Положение, которое необходимо установить.
    /// @param rotation Поворот, который необходимо установить.
    /// @param scale Масштаб, который необходимо установить.
    MAPI void SetPositionRotationScale(Handle t, const XformDesc& desc);

    /// @brief Применяет перенос и вращение к указанному преобразованию (xform).
    /// @param t Дескриптор (handle) преобразуемого объекта, который необходимо обновить.
    /// @param translation Перенос, который нужно применить.
    /// @param rotation Вращение, которое нужно применить.
    MAPI void TranslateRotate(Handle t, const FVec3& translation, const Quaternion& rotation);

    /// Пересчитывает локальную матрицу для преобразования, заданного дескриптором.
    MAPI void CalculateLocal(Handle t);

    /// @brief Извлекает локальную матрицу преобразования из указанного объекта.
    /// Матрица пересчитывается автоматически, если она помечена как устаревшая (dirty). В противном случае возвращается уже вычисленная матрица.
    /// @param t Дескриптор преобразования, матрицу которого требуется получить.
    /// @return Копия локальной матрицы преобразования.
    MAPI const Matrix4D& GetLocal(Handle t);

    /// @brief Получает мировую матрицу для указанного объекта преобразования (xform).
    /// @param t Дескриптор объекта преобразования, для которого требуется получить мировую матрицу.
    /// @return Копия мировой матрицы.
    MAPI const Matrix4D& GetWorld(Handle t);

    /// @brief Возвращает строковое представление объекта преобразования, на который указывает заданный дескриптор.
    /// @param t Дескриптор объекта преобразования, который нужно представить в виде строки.
    /// @return Объект преобразования в строковом формате.
    MAPI MString XformToString(Handle t);

    MAPI void SetWorld(Handle t, const Matrix4D& world);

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
    void MarkDirty(Handle t);
    Handle HandleCreate();
    void HandleDestroy(Handle& t);
    // Выполняет проверку самого дескриптора, а также сопоставляет его с преобразованием (xform), находящимся в позиции, соответствующей индексу дескриптора.
    bool ValidateHandle(Handle handle);
};
