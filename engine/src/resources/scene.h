#pragma once

#include "containers/array.h"
#include "core/graphs/hierarchy_graph.h"
#include "resources/debug/debug_grid.h"
#include "resources/lighting_structures.h"
#include "resources/mesh.h"
#include "resources/terrain.h"

struct FrameData;
struct Frustum;
class Camera;
struct RenderPacket;
struct Viewport;
struct GeometryRenderData;

struct SceneAttachment {
    SceneNodeAttachmentType AttachmentType;
    // Дескриптор (handle) в графе иерархии.
    Handle HierarchyNodeHandle;
    // Дескриптор, служащий индексом в массиве ресурсов заданного типа (например, мешей).
    Handle ResourceHandle;
};

enum class SceneFlag {
    None = 0,
    /// @brief Указывает, можно ли сохранить сцену после внесения в нее изменений 
    /// (например, режим «только для чтения» используется во время выполнения, 
    /// режим записи — в редакторе и т. д.).
    Readonly = 1
};

// Битовые флаги, используемые при загрузке сцены и т. п.
using SceneFlags = u32;

struct SceneNodeMetadata {
    // Метаданные считаются устаревшими или отсутствующими, если задан идентификатор INVALID::ID.
    u32 id;

    // Имя узла.
    MString name;
};

struct SceneStaticMeshMetadata {
    MString ResourceName;
};

struct SceneTerrainMetadata {
    MString name;
    MString ResourceName;
};

struct SceneSkyboxMetadata {
    MString CubemapName;
};

class Scene 
{
public:
    u32 id;
    SceneFlags flags;
    ResourceState state;
    bool enabled;

    MString name;
    MString description;
    MString ResourceName;
    MString ResourceFullPath;

    // Массив направленных источников света.
    DArray<DirectionalLight> DirLights;
    // ЗАДАЧА: Удалить это
    // Индексы массива вложений для поиска в xform.
    DArray<u32> DirectionalLightAttachmentIndices;
    // Массив вложений для сцены для направленного освещения.
    DArray<SceneAttachment> DirectionalLightAttachments;

    DArray<PointLight> PointLights;
    // ЗАДАЧА: Удалить это
    // Индексы массива вложений для поиска в xform.
    DArray<u32> PointLightAttachmentIndices;
    // Массив вложений сцены для точечного освещения.
    DArray<SceneAttachment> PointLightAtachments;

    DArray<Mesh> meshes;
    // ЗАДАЧА: Удалить это
    // Индексы массива вложений для поиска в xform.
    DArray<u32> MeshAttachmentIndices;
    // Вложения сцены для сеток.
    DArray<SceneAttachment> MeshAttachments;
    // Метаданные сетки.
    DArray<SceneStaticMeshMetadata> MeshMetadata;

    DArray<Terrain> terrains;
    // ЗАДАЧА: Удалить это
    // Индексы массива вложений для поиска в xform.
    DArray<u32> TerrainAttachmentIndices;
    // Вложения сцен для ландшафтов.
    DArray<SceneAttachment> TerrainAttachments;
    // Метаданные местности.
    DArray<SceneTerrainMetadata> TerrainMetadata;

    DArray<class Skybox> skyboxes;
    // ЗАДАЧА: Удалить это
    // Индексы массива вложений для поиска в xform.
    DArray<u32> SkyboxAttachmentIndices;
    // Вложения сцен для скайбоксов.
    DArray<SceneAttachment> SkyboxAttachments;
    // Метаданные скайбокса.
    DArray<SceneSkyboxMetadata> SkyboxMetadata;

    // Сетка для сцены.
    DebugGrid grid;

    // Указатель на конфигурацию сцены, если она указана.
    struct SceneConfig* config;

    HierarchyGraph hierarchy;

    // Массив метаданных узла, индексированный дескриптором графа иерархии.
    // Помечено как неиспользуемое по id == INVALID::ID
    // Размер этого массива всегда равен максимальному id+1. Не сжимается при разрушении узла.
    SceneNodeMetadata* NodeMetadata;

    // Количество выделенных в данный момент метаданных node_metadata.
    u32 NodeMetadataCount;

    Scene() = default;
    // constexpr Scene() : id(GlobalSceneID++), state(ResourceState::Uninitialized), enabled(false), name(), description(), DirLight(nullptr), PointLights(), meshes(), terrains(), skybox(nullptr), grid(), config(nullptr) {}

    /// @brief Создает новую сцену с заданной конфигурацией со значениями по умолчанию. Ресурсы не выделены. Конфигурация еще не обработана.
    /// @param config Указатель на конфигурацию. Необязательно.
    /// @return True в случае успеха; в противном случае false.
    MAPI bool Create(SceneFlags flags, SceneConfig* config = nullptr);

    /// @brief Уничтожает заданную сцену. Сначала выполняет выгрузку, если сцена загружена.
    /// @return True в случае успеха; в противном случае false.
    bool Destroy();

    /// @brief Выполняет процедуры инициализации на сцене, включая конфигурацию обработки (если она указана) и иерархию каркаса.
    /// @return True в случае успеха; в противном случае false.
    MAPI bool Initialize();

    /// @brief Выполняет процедуры загрузки и выделения ресурсов на заданной сцене.
    /// @return True в случае успеха; в противном случае false.
    MAPI bool Load();

    /// @brief Выполняет процедуры выгрузки и освобождения ресурсов на заданной сцене.
    /// @return True в случае успеха; в противном случае false.
    /// @param immediate Выгрузить немедленно, а не в следующем кадре. ПРИМЕЧАНИЕ: может иметь непреднамеренные побочные эффекты при неправильном использовании.
    MAPI bool Unload(bool immediate);

    /// @brief Выполняет все необходимые обновления сцены для указанного кадра.
    /// @param scene ссылка на сцену для обновления.
    /// @param rFrameData константная ссылка на данные текущего кадра.
    /// @return True в случае успеха; в противном случае false.
    MAPI bool Update(const FrameData& rFrameData);

    MAPI void RenderFramePrepare(const FrameData& rFrameData);

    /// @brief Обновляет уровни детализации (LOD) объектов на сцене на основе заданной позиции и дистанций отсечения.
    /// @param ViewPosition позиция наблюдателя, используемая для расчета LOD.
    /// @param NearClip расстояние до ближней плоскости отсечения от позиции наблюдателя.
    /// @param FarClip расстояние до дальней плоскости отсечения от позиции наблюдателя.
    /// @param rFrameData константная ссылка на данные текущего кадра.
    MAPI void UpdateLODfromViewPosition(FVec3 ViewPosition, f32 NearClip, f32 FarClip, const FrameData& rFrameData);

    MAPI bool Raycast(const struct Ray& ray, struct RaycastResult& OutResult);

    MAPI bool DebugRenderDataQuery(/*u32& DataCount, */DArray<GeometryRenderData>* DebugGeometries);
    MAPI bool MeshRenderDataQuery(const Frustum& f, FVec3 center, FrameData& rFrameData, DArray<GeometryRenderData>& OutGeometries);
    MAPI bool MeshRenderDataQueryFromLine(FVec3 direction, FVec3 center, f32 radius, FrameData& rFrameData, DArray<GeometryRenderData>& OutGeometries);

    MAPI bool TerrainRenderDataQuery(const Frustum& f, FVec3 center, FrameData& rFrameData, DArray<GeometryRenderData>& OutTerrainGeometries);
    MAPI bool TerrainRenderDataQueryFromLine(FVec3 direction, FVec3 center, f32 radius, FrameData& rFrameData, DArray<GeometryRenderData>& OutTerrainGeometries);
private:
    static inline u32 GlobalSceneID;

    void NodeInitialize(Handle ParentHandle, SceneNodeConfig& NodeConfig);
    void NodeMetadataEnsureAllocated(u64 HandleIndex);
    void ActualUnload();
};
