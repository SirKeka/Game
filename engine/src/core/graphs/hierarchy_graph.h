/**
 * Граф иерархии управляет иерархией объектов xform. 
 * Сами по себе объекты xform ничего не знают об иерархии — 
 * за это отвечает данный граф. Граф обращается к объекту xform, 
 * чтобы тот выполнил пересчет на основе переданных ему значений.
 *
 * При обновлении графа выполняется его обход, начиная с каждого корня, 
 * с рекурсивным обновлением вниз по дереву. В процессе этого обхода 
 * граф обращается к системе преобразований (xform system), 
 * передает ей сведения о «родителе» (если таковой имеется) 
 * и сохраняет полученный результат в кэше.
 *
 * Процесс этого обновления выглядит следующим образом:
 * - Сформировать список «изменённых» (dirty) узлов. 
 * - Рекурсивно пометить все дочерние узлы этих узлов как «изменённые». 
 * - Обойти граф, начиная с корневых узлов, и сохранить результат операции `parent * local` в качестве кэшированной матрицы для каждого узла. 
 * - Очистить список «изменённых» узлов.
 */

#pragma once

#include "core/handle.h"
#include "containers/darray.h"
#include "math/quaternion.h"

struct FrameData;

struct HierarchyGraphViewNode 
{
    Handle NodeHandle;
    Handle XformHandle;

    // Индекс в массиве узлов представления. Возвращает INVALID_ID, если родитель отсутствует.
    u32 ParentIndex;

    // Массив индексов в массиве узлов представления.
    DArray<u32> children;
};

struct HierarchyGraphView 
{
    // Совокупный список всех узлов представления.
    DArray<HierarchyGraphViewNode> nodes;
    // Массив индексов, указывающих на элементы в массиве узлов.
    DArray<u32> RootIndices;
};

// LEFTOFF: Данная структура узлов и представленный ниже граф, 
// по всей видимости, должны быть скрыты от внешнего мира. 
// Внешние обращения должны осуществляться исключительно через дескрипторы — 
// и никак иначе. Для тех компонентов, которым необходимо иметь 
// представление об иерархии (например, для редактора), можно предусмотреть 
// отдельную внешнюю «структуру-представление», доступную только для чтения.

class MAPI HierarchyQraph
{
public:
    u32 NodesAllocated;
    // Индексы узлов. Существующие узлы соответствуют индексам в массиве. Некорректный дескриптор (handle) означает пустую ячейку.
    Handle* NodeHandles;
    // Индексы родительских узлов во внутреннем массиве узлов.
    u32* ParentIndices;
    // Уровни в иерархии. 0 — корневой узел.
    // ПРИМЕЧАНИЕ: возможно, стоит оставить это только в отладочных сборках, хотя в будущем это может для чего-нибудь пригодиться.
    u8* levels;
    // Флаги для пометки узла как «грязного» (требующего обновления).
    bool* DirtyFlags;

    // Дескрипторы (handles) преобразований (transforms).
    // ПРИМЕЧАНИЕ: дескриптор может быть некорректным — это означает, 
    // что у данного узла нет преобразования. Благодаря этому в иерархии 
    // могут существовать узлы без преобразований (например, для скайбокса/skybox они не требуются).
    Handle* XformHandles;

    // Представление дерева.
    HierarchyGraphView view;

    // constexpr HierarchyQraph() : NodesAllocated(), NodeHandles(), ParentIndices(), levels(), DirtyFlags(), XformHandles(), view() {}
    ~HierarchyQraph() { Destroy(); }

    void Destroy();

    void UpdateTreeViewNode(u32 NodeIndex);
    void Update(const FrameData& rFrameData);
    Handle AddRoot(Handle XformHandle = Handle()) { return AddChild(Handle(), XformHandle); }
    Handle AddChild(Handle ParentNodeHandle = Handle(), Handle XformHandle = Handle()) { return NodeAcquire(ParentNodeHandle.HandleIndex, XformHandle); }
    void RemoveNode(Handle& NodeHandle, bool ReleaseTransform) { NodeRelease(NodeHandle, ReleaseTransform); }
    Quaternion GetWorldRotation(Handle NodeHandle);
    FVec3 GetWorldPosition(Handle NodeHandle);
    FVec3 GetWorldScale(Handle NodeHandle);

private:
    Handle NodeAcquire(u32 ParentIndex, Handle XformHandle);
    void NodeRelease(Handle& NodeHandle, bool ReleaseTransform);
    void ChildLevelsUpdate(u32 ParentIndex);
    void EnsureAllocated(u32 NewNodeCount);
    void BuildViewTreeNodeChildren(u32 ParentIndex);
    void BuildViewTree(HierarchyGraphView& OutView);
    void DestroyViewTree(HierarchyGraphView& view);
};
