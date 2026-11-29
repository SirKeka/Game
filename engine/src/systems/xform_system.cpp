#include "xform_system.h"

#include "core/memory_system.h"
#include "core/asserts.h"
#include "math/matrix4d.h"


constexpr XformSystem::XformSystem(XformSystemConfig& config)
{
    if (config.InitialSlotCount == 0) {
        MERROR("Значение XformSystemConfig.InitialSlotCount должно быть больше 0. Установлено значение по умолчанию — 128.");
        config.InitialSlotCount = 128;
    }

    EnsureAllocated(config.InitialSlotCount);

    // Аннулировать все идентификаторы.
    for (u32 i = 0; i < config.InitialSlotCount; ++i) {
        ids[i].UniqueID = INVALID::U64ID;
    }

    DirtyListReset();
}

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

void XformSystem::DirtyListAdd(Handle t)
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
