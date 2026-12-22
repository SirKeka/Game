#include "xform_system.h"

#include "core/memory_system.h"
#include "core/asserts.h"
#include "math/matrix4d.h"

void XformSystem::Shutdown()
{
    if (LocalMatrices) {
        MemorySystem::FreeAligned(LocalMatrices, sizeof(Matrix4D) * allocated, 16, Memory::Transform);
        LocalMatrices = nullptr;
    }

    if (WorldMatrices) {
        MemorySystem::FreeAligned(WorldMatrices, sizeof(Matrix4D) * allocated, 16, Memory::Transform);
        WorldMatrices = nullptr;
    }

    if (positions) {
        MemorySystem::FreeAligned(positions, sizeof(FVec3) * allocated, 16, Memory::Transform);
        positions = nullptr;
    }

    if (rotations) {
        MemorySystem::FreeAligned(rotations, sizeof(Quaternion) * allocated, 16, Memory::Transform);
        rotations = nullptr;
    }

    if (scales) {
        MemorySystem::FreeAligned(scales, sizeof(FVec3) * allocated, 16, Memory::Transform);
        scales = nullptr;
    }

    if (ids) {
        MemorySystem::FreeAligned(ids, sizeof(Identifier) * allocated, 16, Memory::Transform);
        ids = nullptr;
    }

    if (LocalDirtyHandles) {
        MemorySystem::FreeAligned(LocalDirtyHandles, sizeof(u32) * allocated, 16, Memory::Transform);
        LocalDirtyHandles = nullptr;
    }
}

bool XformSystem::Update(void *state, FrameData &rFrameData)
{
    // ЗАДАЧА: Обновить локальные переменные для изменённых преобразований, сбросить список.
    return true;
}

Handle XformSystem::XformCreate()
{
    Handle handle = HandleCreate();
    u32 i = handle.HandleIndex;
    positions[i] = FVec3();
    rotations[i] = Quaternion::Identity();
    scales[i] = FVec3::One();
    LocalMatrices[i] = Matrix4D::MakeIdentity();
    WorldMatrices[i] = Matrix4D::MakeIdentity();
    // ПРИМЕЧАНИЕ: Это не добавляется в список изменённых элементов, поскольку значения по умолчанию образуют единичную матрицу.
    return handle;
}

Handle XformSystem::XformCreate(const FVec3& position)
{
    Handle handle = HandleCreate();
    u32 i = handle.HandleIndex;
    positions[i] = position;
    rotations[i] = Quaternion::Identity();
    scales[i] = FVec3::One();
    LocalMatrices[i] = Matrix4D::MakeIdentity();
    WorldMatrices[i] = Matrix4D::MakeIdentity();
    // ПРИМЕЧАНИЕ: Это не добавляется в список изменённых элементов, поскольку значения по умолчанию образуют единичную матрицу.
    return handle;
}

MAPI Handle XformSystem::XformCreate(const FVec3& position, const Quaternion& rotation, const FVec3& scale)
{
    Handle handle = HandleCreate();
    u32 i = handle.HandleIndex;
    positions[i] = position;
    rotations[i] = rotation;
    scales[i] = scale;
    LocalMatrices[i] = Matrix4D::MakeIdentity();
    WorldMatrices[i] = Matrix4D::MakeIdentity();
    // ПРИМЕЧАНИЕ: Это не добавляется в список изменённых элементов, поскольку значения по умолчанию образуют единичную матрицу.
    return handle;
}

Handle XformSystem::XformCreate(const XformDesc &desc)
{
    Handle handle = HandleCreate();
    u32 i = handle.HandleIndex;
    positions[i] = desc.position;
    rotations[i] = desc.rotation;
    scales[i] = desc.scale;
    LocalMatrices[i] = Matrix4D::MakeIdentity();
    WorldMatrices[i] = Matrix4D::MakeIdentity();
    // ПРИМЕЧАНИЕ: Это не добавляется в список изменённых элементов, поскольку значения по умолчанию образуют единичную матрицу.
    return handle;
}

// Handle XformSystem::XformCreate(const Quaternion& rotation)
// {
//     Handle handle = HandleCreate();
//     u32 i = handle.HandleIndex;
//     positions[i] = FVec3();
//     rotations[i] = rotation;
//     scales[i] = FVec3::One();
//     LocalMatrices[i] = Matrix4D::MakeIdentity();
//     WorldMatrices[i] = Matrix4D::MakeIdentity();
//     // Добавь в «грязный» список.
//     DirtyListAdd(handle);
//     return handle;
// }

Handle XformSystem::XformCreate(const Matrix4D &m)
{
    Handle handle = HandleCreate();
    u32 i = handle.HandleIndex;
    positions[i] = FVec3();
    rotations[i] = Quaternion::Identity();
    scales[i] = FVec3::One();
    LocalMatrices[i] = Matrix4D::MakeIdentity();
    WorldMatrices[i] = Matrix4D::MakeIdentity();
    // ПРИМЕЧАНИЕ: Это не добавляется в список изменённых элементов, поскольку значения по умолчанию образуют единичную матрицу.
    return handle;
}

FVec3 XformSystem::GetPosition(Handle t)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недействительный дескриптор; в качестве позиции возвращается нулевой вектор.");
        return FVec3();
    }
    return positions[t.HandleIndex];
}

void XformSystem::SetPosition(Handle t, const FVec3 &position)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        positions[t.HandleIndex] = position;
        MarkDirty(t);
    }
}

void XformSystem::Translate(Handle t, const FVec3 &translation)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        positions[t.HandleIndex] += translation;
        MarkDirty(t);
    }
}

Quaternion XformSystem::GetRotation(Handle t)
{
    if (!ValidateHandle(t)) {
        MWARN("Invalid handle passed, returning identity vector as rotation.");
        return Quaternion::Identity();
    }
    return rotations[t.HandleIndex];
}

void XformSystem::SetRotation(Handle t, const Quaternion &rotation)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        rotations[t.HandleIndex] = rotation;
        MarkDirty(t);
    }
}

void XformSystem::Rotate(Handle t, const Quaternion &rotation)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        rotations[t.HandleIndex] *= rotation;
        MarkDirty(t);
    }
}

FVec3 XformSystem::GetScale(Handle t)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор; в качестве масштаба возвращается один вектор.");
        return FVec3();
    }
    return scales[t.HandleIndex];
}

void XformSystem::SetScale(Handle t, const FVec3 &scale)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        scales[t.HandleIndex] = scale;
        MarkDirty(t);
    }
}

void XformSystem::Scale(Handle t, const FVec3 &scale)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        scales[t.HandleIndex] *= scale;
        MarkDirty(t);
    }
}

void XformSystem::SetPositionRotation(Handle t, const FVec3 &position, const Quaternion &rotation)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        positions[t.HandleIndex] = position;
        rotations[t.HandleIndex] = rotation;
        MarkDirty(t);
    }
}

void XformSystem::SetPositionRotationScale(Handle t, const XformDesc& desc)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        positions[t.HandleIndex] = desc.position;
        rotations[t.HandleIndex] = desc.rotation;
        scales[t.HandleIndex] = desc.scale;
        MarkDirty(t);
    }
}

void XformSystem::TranslateRotate(Handle t, const FVec3 &translation, const Quaternion &rotation)
{
    if (!ValidateHandle(t)) {
        MWARN("Передан недопустимый дескриптор, никаких действий не выполнено.");
    } else {
        positions[t.HandleIndex] += translation;
        rotations[t.HandleIndex] *= rotation;
        MarkDirty(t);
    }
}

void XformSystem::CalculateLocal(Handle t)
{
    if (!t.IsInvalid()) {
        u32 index = t.HandleIndex;
        // ЗАДАЧА: investigate mat4_from_translation_rotation_scale
        LocalMatrices[index] = Matrix4D(rotations[index]) * Matrix4D::MakeTranslation(positions[index]);
        LocalMatrices[index] = Matrix4D::MakeScale(scales[index]) * LocalMatrices[index];
    }
}

const Matrix4D& XformSystem::GetLocal(Handle t)
{
    if (!t.IsInvalid()) {
        u32 index = t.HandleIndex;
        return LocalMatrices[index];
    }

    MWARN("В XformSystem::GetLocal передан некорректный дескриптор. Возвращается единичная матрица.");
    return Matrix4D::MakeIdentity();
}

const Matrix4D& XformSystem::GetWorld(Handle t)
{
    if (!t.IsInvalid()) {
        return WorldMatrices[t.HandleIndex];
    }

    MWARN("В XformSystem::GetWorld передан некорректный дескриптор. Возвращается единичная матрица.");
    return Matrix4D::MakeIdentity();
}

MString XformSystem::XformToString(Handle t)
{
    if (!t.IsInvalid()) {
        u32 index = t.HandleIndex;
        FVec3 position = positions[index];
        FVec3 scale = scales[index];
        Quaternion rotation = rotations[index];

        char buffer[512]{};
        MString::Format(buffer, "%f %f %f %f %f %f %f %f %f %f",
                      position.x,
                      position.y,
                      position.z,
                      rotation.x,
                      rotation.y,
                      rotation.z,
                      rotation.w,
                      scale.x,
                      scale.y,
                      scale.z);
        return MString(buffer);
    }

    MERROR("В XformSystem::XformToString передан недопустимый дескриптор. Возвращается null.");
    return MString();
}

void XformSystem::SetWorld(Handle t, const Matrix4D &world)
{
    if (!t.IsInvalid()) {
        WorldMatrices[t.HandleIndex] = world;
    }
}

void XformSystem::EnsureAllocated(u32 SlotCount)
{
    MASSERT_MSG(SlotCount % 8 == 0, "Для XformSystem::EnsureAllocated требуется, чтобы новое значение SlotCount было кратно 8.");

    if (allocated < SlotCount) {
        // Подготовьте массивы данных, начав с матриц. Их следует выровнять по границе 16 бит, чтобы в дальнейшем было проще внедрить поддержку SIMD.
        Matrix4D* NewLocalMatrices = (Matrix4D*)MemorySystem::AllocateAligned(sizeof(Matrix4D) * SlotCount, 16, Memory::Transform);
        if (LocalMatrices) {
            MemorySystem::CopyMem(NewLocalMatrices, LocalMatrices, sizeof(Matrix4D) * allocated);
            MemorySystem::FreeAligned(LocalMatrices, sizeof(Matrix4D) * allocated, 16, Memory::Transform);
        }
        LocalMatrices = NewLocalMatrices;

        Matrix4D* NewWorldMatrices = (Matrix4D*)MemorySystem::AllocateAligned(sizeof(Matrix4D) * SlotCount, 16, Memory::Transform);
        if (WorldMatrices) {
            MemorySystem::CopyMem(NewWorldMatrices, WorldMatrices, sizeof(Matrix4D) * allocated);
            MemorySystem::FreeAligned(WorldMatrices, sizeof(Matrix4D) * allocated, 16, Memory::Transform);
        }
        WorldMatrices = NewWorldMatrices;

        // Также выровняйте позиции, повороты и масштабы — это пригодится в дальнейшем для использования SIMD.
        FVec3* NewPositions = (FVec3*)MemorySystem::AllocateAligned(sizeof(FVec3) * SlotCount, 16, Memory::Transform);
        if (positions) {
            MemorySystem::CopyMem(NewPositions, positions, sizeof(FVec3) * allocated);
            MemorySystem::FreeAligned(positions, sizeof(FVec3) * allocated, 16, Memory::Transform);
        }
        positions = NewPositions;

        Quaternion* NewRotations = (Quaternion*)MemorySystem::AllocateAligned(sizeof(Quaternion) * SlotCount, 16, Memory::Transform);
        if (rotations) {
            MemorySystem::CopyMem(NewRotations, rotations, sizeof(Quaternion) * allocated);
            MemorySystem::FreeAligned(rotations, sizeof(Quaternion) * allocated, 16, Memory::Transform);
        }
        rotations = NewRotations;

        FVec3* new_scales = (FVec3*)MemorySystem::AllocateAligned(sizeof(FVec3) * SlotCount, 16, Memory::Transform);
        if (scales) {
            MemorySystem::CopyMem(new_scales, scales, sizeof(FVec3) * allocated);
            MemorySystem::FreeAligned(scales, sizeof(FVec3) * allocated, 16, Memory::Transform);
        }
        scales = new_scales;

        // Идентификаторы выравнивать не обязательно, но всё же сделайте это, раз уж всё остальное выровнено.
        Identifier* NewIDs = (Identifier*)MemorySystem::AllocateAligned(sizeof(Identifier) * SlotCount, 16, Memory::Transform);
        if (ids) {
            MemorySystem::CopyMem(NewIDs, ids, sizeof(Identifier) * allocated);
            MemorySystem::FreeAligned(ids, sizeof(Identifier) * allocated, 16, Memory::Transform);
        }
        ids = NewIDs;

        // Список изменённых дескрипторов (dirty handles) также не обязательно выравнивать, но сделайте это — по той же причине.
        u32* NewDirtyHandles = (u32*)MemorySystem::AllocateAligned(sizeof(u32) * SlotCount, 16, Memory::Transform);
        if (LocalDirtyHandles) {
            MemorySystem::CopyMem(NewDirtyHandles, LocalDirtyHandles, sizeof(u32) * allocated);
            MemorySystem::FreeAligned(LocalDirtyHandles, sizeof(u32) * allocated, 16, Memory::Transform);
        }
        LocalDirtyHandles = NewDirtyHandles;

        // Убедитесь, что значение количества выделенных элементов актуально.
        allocated = SlotCount;
    }
}

void XformSystem::DirtyListReset()
{
    for (u32 i = 0; i < LocalDirtyCount; ++i) {
        LocalDirtyHandles[i] = INVALID::ID;
    }
    LocalDirtyCount = 0;
}

void XformSystem::MarkDirty(Handle t)
{
    for (u32 i = 0; i < LocalDirtyCount; ++i) {
        if (LocalDirtyHandles[i] == t.HandleIndex) {
            // Уже на месте — ничего не делай.
            return;
        }
    }
    LocalDirtyHandles[LocalDirtyCount] = t.HandleIndex;
    LocalDirtyCount++;
}

Handle XformSystem::HandleCreate()
{
    Handle handle;
    u32 XformCount = allocated;
    for (u32 i = 0; i < XformCount; ++i) {
        if (ids[i].UniqueID == INVALID::U64ID) {
            // Найдена запись. Заполните поле handle и обновите UniqueID.UniqueID.
            handle = Handle(i);
            ids[i].UniqueID = handle.UniqueID.UniqueID;
            return handle;
        }
    }

    // Свободных ячеек нет — расширьте массив и используйте первую ячейку в добавленной области памяти.
    EnsureAllocated(allocated * 2);
    handle = Handle(XformCount);
    ids[XformCount].UniqueID = handle.UniqueID.UniqueID;
    return handle;
}

void XformSystem::HandleDestroy(Handle &t)
{
    if (t.HandleIndex != INVALID::ID) {
        ids[t.HandleIndex].UniqueID = INVALID::U64ID;
    }

    t.Invalidate();
}

bool XformSystem::ValidateHandle(Handle handle)
{
    if (handle.IsInvalid()) {
        MTRACE("Проверка дескриптора не удалась, поскольку дескриптор является недопустимым.");
        return false;
    }

    if (handle.HandleIndex >= allocated) {
        MTRACE("Указанный индекс дескриптора выходит за допустимые пределы: %u", handle.HandleIndex);
        return false;
    }

    // Выполните проверку на совпадение.
    return ids[handle.HandleIndex].UniqueID == handle.UniqueID.UniqueID;
}
