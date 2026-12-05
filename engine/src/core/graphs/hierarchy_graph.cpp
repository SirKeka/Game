#include "hierarchy_graph.h"
#include "core/systems_manager.h"
#include "containers/stack.h"
#include "math/matrix4d.h"
#include "systems/xform_system.h"

void HierarchyQraph::Destroy()
{
    if (NodeHandles) {
        DestroyArray(NodeHandles, sizeof(Handle) * NodesAllocated);
        NodeHandles = nullptr;
    }

    if (ParentIndices) {
        DestroyArray(ParentIndices, sizeof(u32) * NodesAllocated);
        ParentIndices = nullptr;
    }

    if (levels) {
        DestroyArray(levels, sizeof(u8) * NodesAllocated);
        levels = nullptr;
    }

    if (DirtyFlags) {
        DestroyArray(DirtyFlags, sizeof(bool) * NodesAllocated);
        DirtyFlags = nullptr;
    }

    if (XformHandles) {
        DestroyArray(XformHandles, sizeof(Handle) * NodesAllocated);
        XformHandles = nullptr;
    }

    NodesAllocated = 0;

    DestroyViewTree(view);
}

void HierarchyQraph::UpdateTreeViewNode(u32 NodeIndex)
{
    if (NodeIndex == INVALID::ID) {
        return;
    }

    HierarchyGraphViewNode& node = view.nodes[NodeIndex];

    if (node.XformHandle.IsInvalid()) {
        return;
    }

    // Обновите локальную матрицу.
    // ЗАДАЧА: Проверьте, не устарела ли она (требуется ли обновление).
    auto XformSys = SystemsManager::GetXformSystem();
    XformSys->CalculateLocal(node.XformHandle);
    Matrix4D NodeLocal = XformSys->GetLocal(node.XformHandle);

    // Вычислите и присвойте мировую матрицу.
    Matrix4D world;
    if (node.ParentIndex != INVALID::ID) {
        HierarchyGraphViewNode* parent = &view.nodes[node.ParentIndex];
        Handle ParentXformHandle = parent->XformHandle;
        while (ParentXformHandle.IsInvalid()) {
            u32 ParentIndex = parent->ParentIndex;
            parent = &view.nodes[ParentIndex];
            if (parent) {
                ParentXformHandle = parent->XformHandle;
            } else {
                ParentXformHandle = Handle();
                break;
            }
        }
        if (ParentXformHandle.IsInvalid()) {
            // Выше по иерархии нет родительского объекта с компонентом трансформации — используйте только локальную матрицу.
            world = NodeLocal;
        } else {
            Matrix4D ParentWorld = XformSys->GetWorld(ParentXformHandle);
            world = NodeLocal * ParentWorld;
        }
    } else {
        world = NodeLocal;
    }
    XformSys->SetWorld(node.XformHandle, world);

    if (node.children) {
        u32 ChildCount = node.children.Length();
        for (u32 i = 0; i < ChildCount; ++i) {
            // Обработайте дочерние объекты, основываясь на мировой матрице текущего узла.
            UpdateTreeViewNode(node.children[i]);
        }
    }
}

void HierarchyQraph::Update(const FrameData &rFrameData)
{
    // Удалите старое дерево.
    DestroyViewTree(view);

    // Постройте дерево представлений.
    BuildViewTree(view);

    // Обходите дерево и обновляйте преобразования.
    u32 RootCount = view.RootIndices.Length();
    for (u32 i = 0; i < RootCount; ++i) {
        // У корней нет родительских элементов, поэтому матрица преобразования в мировые координаты не передается.
        UpdateTreeViewNode(view.RootIndices[i]);
    }
}

Quaternion HierarchyQraph::GetWorldRotation(Handle NodeHandle)
{
    if (NodeHandle.IsInvalid()) {
        MERROR("При получении мирового вращения передан некорректный дескриптор. Возвращается единичное вращение.");
        return Quaternion::Identity(); 
    }

    Stack<Quaternion> RotStack {};

    u32 HandleIndex = NodeHandle.HandleIndex;
    u32 ParentIndex = ParentIndices[HandleIndex];
    // Сначала поместите текущее «локальное» вращение в стек.
    auto XformSys = SystemsManager::GetXformSystem();
    Quaternion rot = XformSys->GetRotation(XformHandles[HandleIndex]);
    RotStack.Push(rot);
    while (ParentIndex != INVALID::ID) {
        // Получите вращение родительского преобразования (transform) и поместите его в стек.
        Handle XformHandle = XformHandles[ParentIndex];
        rot = XformSys->GetRotation(XformHandle);
        RotStack.Push(rot);

        HandleIndex = ParentIndex;
        ParentIndex = ParentIndices[HandleIndex];
    }

    Quaternion WorldRot = Quaternion::Identity();
    while (RotStack.ElementCount) {
        Quaternion r;
        if (!RotStack.Pop(r)) {
            MERROR("Не удалось извлечь значение из стека вращений. Результат может быть некорректным.");
        } else {
            WorldRot = WorldRot * r;
        }
    }

    return WorldRot;
}

FVec3 HierarchyQraph::GetWorldPosition(Handle NodeHandle)
{
    if (NodeHandle.IsInvalid()) {
        MERROR("При получении мировых координат передан некорректный дескриптор. Возвращаются нулевые координаты.");
        return FVec3();
    }

    Matrix4D world = SystemsManager::GetXformSystem()->GetWorld(XformHandles[NodeHandle.HandleIndex]);

    return world.Position();
}

FVec3 HierarchyQraph::GetWorldScale(Handle NodeHandle)
{
    if (NodeHandle.IsInvalid()) {
        MERROR("При получении мирового вращения передан некорректный дескриптор. Возвращается единичный вектор.");
        return FVec3::One();
    }

    Stack<FVec3> ScaleStack;

    u32 HandleIndex = NodeHandle.HandleIndex;
    u32 ParentIndex = ParentIndices[HandleIndex];
    // Сначала поместите текущий «локальный» масштаб в стек.
    auto XformSys = SystemsManager::GetXformSystem();
    FVec3 scale = XformSys->GetScale(XformHandles[HandleIndex]);
    ScaleStack.Push(scale);
    while (ParentIndex != INVALID::ID) {
        // Получите масштаб родительского преобразования и поместите его в стек.
        Handle XformHandle = XformHandles[ParentIndex];
        scale = XformSys->GetScale(XformHandle);
        ScaleStack.Push(scale);

        HandleIndex = ParentIndex;
        ParentIndex = ParentIndices[HandleIndex];
    }

    FVec3 WorldScale = FVec3::One();
    while (ScaleStack.ElementCount) {
        FVec3 s;
        if (!ScaleStack.Pop(s)) {
            MERROR("Не удалось извлечь значение из стека масштабов. Результат может быть некорректным.");
        } else {
            WorldScale = WorldScale * s;
        }
    }

    return WorldScale;
}

Handle HierarchyQraph::NodeAcquire(u32 ParentIndex, Handle XformHandle)
{
    for (u32 i = 0; i < NodesAllocated; ++i) {
        if (NodeHandles[i].IsInvalid()) {
            // Найден свободный слот. Задаются дескриптор (handle) и идентификатор (id).
            NodeHandles[i] = Handle(i);
            // Если родительский элемент — INVALID_ID, значит, это корневой узел. В противном случае узел размещается в иерархии под указанным родительским элементом.
            levels[i] = ParentIndex == INVALID::ID ? 0 : levels[ParentIndex] + 1;
            ParentIndices[i] = ParentIndex;
            DirtyFlags[i] = false;
            XformHandles[i] = XformHandle;

            return NodeHandles[i];
        }
    }

    // Если выполнение дошло до этого этапа, значит, в таблице не осталось свободного места. 
    // Необходимо выполнить перераспределение памяти (realloc) и перенести данные в более крупный список. 
    // Увеличение размера вдвое должно быть достаточным.
    u32 NewIndex = NodesAllocated;
    EnsureAllocated(NodesAllocated ? (NodesAllocated * 2) : 1);

    // Первый свободный слот окажется в только что выделенном блоке памяти, сразу после завершения существующего блока.
    NodeHandles[NewIndex] = Handle(NewIndex);
    // Если родительский элемент — INVALID_ID, значит, это корневой узел. В противном случае узел размещается в иерархии под указанным родительским элементом.
    levels[NewIndex] = ParentIndex == INVALID::ID ? 0 : levels[ParentIndex] + 1;
    ParentIndices[NewIndex] = ParentIndex;
    DirtyFlags[NewIndex] = false;
    XformHandles[NewIndex] = XformHandle;

    return NodeHandles[NewIndex];
}

void HierarchyQraph::NodeRelease(Handle &NodeHandle, bool ReleaseTransform)
{
    if (NodeHandle.IsInvalid()) {
        MERROR("Предпринята попытка освободить узел с использованием недействительного дескриптора. Действие не выполнено.");
    } else {
        u32 HandleIndex = NodeHandle.HandleIndex;
        if (NodeHandle.UniqueID.UniqueID != NodeHandles[HandleIndex].UniqueID.UniqueID) {
            MERROR("Предпринята попытка освободить узел с использованием устаревшего дескриптора. Действие не выполнено.");
        } else {
            // Дескриптор является действительным и соответствует узлу. 
            // Все дочерние узлы данного узла перемещаются вверх по иерархии. 
            // В результате они могут стать корневыми узлами.
            // Рекурсивно обновить уровни дочерних узлов. 
            // Это означает, что уровни должны быть обновлены также для «потомков» дочерних узлов.
            ChildLevelsUpdate(ParentIndices[HandleIndex]);

            // Вернуть запись узла в список, сделав все её поля недействительными.
            ParentIndices[HandleIndex] = INVALID::ID;
            levels[HandleIndex] = INVALID::U8ID;
            DirtyFlags[HandleIndex] = false;

            // Освободить преобразование (xform), если это необходимо, и сделать дескриптор недействительным.
            if (ReleaseTransform) {

                SystemsManager::GetXformSystem()->XformDestroy(XformHandles[HandleIndex]);
            }
            XformHandles[HandleIndex].Invalidate();

            // Наконец, сделать недействительным сам дескриптор узла.
            NodeHandles[HandleIndex].Invalidate();
            // Также выполнить операцию для переданного дескриптора.
            NodeHandle.Invalidate();
        }
    }
}

void HierarchyQraph::ChildLevelsUpdate(u32 ParentIndex)
{
    // Если родитель отсутствует, узел становится корнем. В противном случае он размещается под родителем.
    u32 NewLevel = ParentIndex == INVALID::ID ? 0 : levels[ParentIndex] + 1;
    for (u32 i = 0; i < NodesAllocated; ++i) {
        if (ParentIndices[i] == ParentIndex) {
            levels[i] = NewLevel;
            // Выполняется рекурсивный обход дерева.
            ChildLevelsUpdate(i);
        }
    }
}

void HierarchyQraph::EnsureAllocated(u32 NewNodeCount)
{
    if (NodesAllocated <= NewNodeCount) {
        // Выполните перераспределение памяти для всех массивов.
        Handle* NewNodeHandles = (Handle*)MemorySystem::Allocate(sizeof(Handle) * NewNodeCount, Memory::Array);
        if (NodeHandles) {
            MemorySystem::CopyMem(NewNodeHandles, NodeHandles, sizeof(Handle) * NodesAllocated);
            DestroyArray(NodeHandles, sizeof(Handle) * NodesAllocated);
        }
        NodeHandles = NewNodeHandles;
        // Пометьте все новые элементы в массиве как недействительные.
        for (u32 NodeHandleIndex = NodesAllocated; NodeHandleIndex < NewNodeCount; ++NodeHandleIndex) {
            NodeHandles[NodeHandleIndex] = Handle();
        }

        u32* NewParentIndices = (u32*)MemorySystem::Allocate(sizeof(u32) * NewNodeCount, Memory::Array);
        if (ParentIndices) {
            MemorySystem::CopyMem(NewParentIndices, ParentIndices, sizeof(u32) * NodesAllocated);
            DestroyArray(ParentIndices, sizeof(u32) * NodesAllocated);
        }
        ParentIndices = NewParentIndices;
        // Пометьте все новые элементы в массиве как недействительные.
        for (u32 ParentIndex = NodesAllocated; ParentIndex < NewNodeCount; ++ParentIndex) {
            ParentIndices[ParentIndex] = INVALID::ID;
        }

        u8* NewLevels = (u8*)MemorySystem::Allocate(sizeof(u8) * NewNodeCount, Memory::Array);
        if (levels) {
            MemorySystem::CopyMem(NewLevels, levels, sizeof(u8) * NodesAllocated);
            DestroyArray(levels, sizeof(u8) * NodesAllocated);
        }
        levels = NewLevels;

        bool* NewDirtyFlags = (bool*)MemorySystem::Allocate(sizeof(bool) * NewNodeCount, Memory::Array);
        if (DirtyFlags) {
            MemorySystem::CopyMem(NewDirtyFlags, DirtyFlags, sizeof(bool) * NodesAllocated);
            DestroyArray(DirtyFlags, sizeof(bool) * NodesAllocated);
        }
        DirtyFlags = NewDirtyFlags;

        Handle* NewXformHandles = (Handle*)MemorySystem::Allocate(sizeof(Handle) * NewNodeCount, Memory::Array);
        if (XformHandles) {
            MemorySystem::CopyMem(NewXformHandles, XformHandles, sizeof(Handle) * NodesAllocated);
            DestroyArray(XformHandles, sizeof(Handle) * NodesAllocated);
        }
        XformHandles = NewXformHandles;
        // Пометьте все новые элементы в массиве как недействительные.
        for (u32 XformHandleIndex = NodesAllocated; XformHandleIndex < NewNodeCount; ++XformHandleIndex) {
            XformHandles[XformHandleIndex] = Handle();
        }

        NodesAllocated = NewNodeCount;
    }
}

void HierarchyQraph::BuildViewTreeNodeChildren(u32 ParentIndex)
{
    for (u32 i = 0; i < NodesAllocated; ++i) {
        HierarchyGraphViewNode& parent = view.nodes[ParentIndex];
        if (ParentIndices[i] == parent.NodeHandle.HandleIndex) {
            // Нашёл ребёнка.
            HierarchyGraphViewNode& node = view.nodes.Acquire();
            node.NodeHandle = NodeHandles[i];
            node.XformHandle = XformHandles[i];
            node.ParentIndex = ParentIndex;

            u32 NodeIndex = view.nodes.Length() - 1;

            // Рекурсивный вызов
            BuildViewTreeNodeChildren(NodeIndex);

            // Добавить в список дочерних элементов.
            parent.children.PushBack(NodeIndex);
        }
    }
}

void HierarchyQraph::BuildViewTree(HierarchyGraphView &OutView)
{
    for (u32 i = 0; i < NodesAllocated; ++i) {
        // Работать только с корневыми узлами.
        if (!NodeHandles[i].IsInvalid() && ParentIndices[i] == INVALID::ID) {

            HierarchyGraphViewNode& node = view.nodes.Acquire();
            node.NodeHandle = NodeHandles[i];
            node.XformHandle = XformHandles[i];
            node.ParentIndex = INVALID::ID;

            u32 RootIndex = view.nodes.Length() - 1;

            // Выполнить рекурсию.
            BuildViewTreeNodeChildren(RootIndex);

            // Добавить в список корневых узлов.
            OutView.RootIndices.PushBack(RootIndex);
        }
    }
}

static void DestroyViewTreeNode(HierarchyGraphView& view, HierarchyGraphViewNode &node)
{
    // Сначала разберитесь с дочерними элементами, если они есть
    if (node.children) {
        u32 ChildCount = node.children.Length();
        for (u32 i = 0; i < ChildCount; ++i) {
            HierarchyGraphViewNode& child = view.nodes[node.children[i]];
            DestroyViewTreeNode(view, child);
        }
        node.children.Destroy();
    }
}

void HierarchyQraph::DestroyViewTree(HierarchyGraphView &view)
{
    if (view.RootIndices) {
        u32 RootCount = view.RootIndices.Length();

        for (u32 i = 0; i < RootCount; ++i) {
            HierarchyGraphViewNode& root = view.nodes[view.RootIndices[i]];
            DestroyViewTreeNode(view, root);
        }

        view.RootIndices.Destroy();
    }
}
