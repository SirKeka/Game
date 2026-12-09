#pragma once

#include "containers/array.h"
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

enum SceneFlag {
    SCENE_FLAG_NONE = 0,
    /// @brief Указывает, можно ли сохранить сцену после внесения в нее изменений 
    /// (например, режим «только для чтения» используется во время выполнения, 
    /// режим записи — в редакторе и т. д.).
    SCENE_FLAG_READONLY = 1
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

class MAPI Scene 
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

    // Единственный указатель на направленный свет.
    DArray<DirectionalLight> DirLight;

    DArray<PointLight> PointLights;
    DArray<Mesh> meshes;
    DArray<Terrain> terrains;
    DArray<PendingMesh> PendingMeshes;

    struct Skybox* skybox;

    // Сетка для сцены.
    DebugGrid grid;

    // Указатель на конфигурацию сцены, если она указана.
    struct SimpleSceneConfig* config;

    constexpr Scene() : id(GlobalSceneID++), state(ResourceState::Uninitialized), enabled(false), name(), description(), SceneTransform(), DirLight(nullptr), PointLights(), meshes(), terrains(), PendingMeshes(), skybox(nullptr), grid(), config(nullptr) {}

    /// @brief Создает новую сцену с заданной конфигурацией со значениями по умолчанию. Ресурсы не выделены. Конфигурация еще не обработана.
    /// @param config Указатель на конфигурацию. Необязательно.
    /// @return True в случае успеха; в противном случае false.
    bool Create(SimpleSceneConfig* config = nullptr);

    /// @brief Уничтожает заданную сцену. Сначала выполняет выгрузку, если сцена загружена.
    /// @return True в случае успеха; в противном случае false.
    bool Destroy();

    /// @brief Выполняет процедуры инициализации на сцене, включая конфигурацию обработки (если она указана) и иерархию каркаса.
    /// @return True в случае успеха; в противном случае false.
    bool Initialize();

    /// @brief Выполняет процедуры загрузки и выделения ресурсов на заданной сцене.
    /// @return True в случае успеха; в противном случае false.
    bool Load();

    /// @brief Выполняет процедуры выгрузки и освобождения ресурсов на заданной сцене.
    /// @return True в случае успеха; в противном случае false.
    /// @param immediate Выгрузить немедленно, а не в следующем кадре. ПРИМЕЧАНИЕ: может иметь непреднамеренные побочные эффекты при неправильном использовании.
    bool Unload(bool immediate);

    /// @brief Выполняет все необходимые обновления сцены для указанного кадра.
    /// @param scene ссылка на сцену для обновления.
    /// @param rFrameData константная ссылка на данные текущего кадра.
    /// @return True в случае успеха; в противном случае false.
    bool Update(const FrameData& rFrameData);

    void RenderFramePrepare(const struct FrameData& rFrameData);

    /// @brief Обновляет уровни детализации (LOD) объектов на сцене на основе заданной позиции и дистанций отсечения.
    /// @param ViewPosition позиция наблюдателя, используемая для расчета LOD.
    /// @param NearClip расстояние до ближней плоскости отсечения от позиции наблюдателя.
    /// @param FarClip расстояние до дальней плоскости отсечения от позиции наблюдателя.
    /// @param rFrameData константная ссылка на данные текущего кадра.
    void UpdateLODfromViewPosition(FVec3 ViewPosition, f32 NearClip, f32 FarClip, const FrameData& rFrameData);

    /// @brief Добавляет направленый источник освещения на сцену
    /// @param name название направленного источника света
    /// @param light направленный источник освещения
    /// @return True в случае успеха; в противном случае false.
    bool AddDirectionalLight(const char* name, DirectionalLight& light);

    /// @brief Добавляет точечный источник освещения на сцену
    /// @param name название точечного источника света
    /// @param light точечный источник освещения
    /// @return True в случае успеха; в противном случае false.
    bool AddPointLight(const char* name, PointLight& light);

    /// @brief Добавляет сетку на сцену
    /// @param name название сетки
    /// @param m сетка
    /// @return True в случае успеха; в противном случае false.
    bool AddMesh(const char* name, Mesh& m);

    /// @brief Добавляет скайбокс на сцену
    /// @param name название скайбокса
    /// @param sb скайбокс
    /// @return True в случае успеха; в противном случае false.
    bool AddSkybox(const char* name, Skybox& sb);

    /// @brief Добавляет ландшафт на сцену
    /// @param name назване ландшафта
    /// @param terrain ландшафт, который нужно добавить на сцену.
    /// @return True в случае успеха; в противном случае false.
    bool AddTerrain(const char* name, Terrain& terrain);

    /// @brief 
    /// @return Структуру направленного света
    DirectionalLight* GetDirectionalLight(const char* name);

    /// @brief 
    /// @return Структуру точечного освещения
    PointLight* GetPointLight(const char* name);

    /// @brief 
    /// @return Структуру сетки
    Mesh* GetMesh(const MString& name);

    /// @brief 
    /// @return Скайбокс
    Skybox* GetSkybox(const char* name);

    /// @brief 
    /// @param name название ландшафта, который нужно получить из сцены
    /// @return Ландшафт
    Terrain* GetTerrain(const char* name);

    Transform* GetTransform(Identifier UniqueID);

    /// @brief Удаляет направленный источник освещения из сцены
    /// @param light направленный источник освещения
    /// @return true если удаление прошло успешно, иначе false
    bool RemoveDirectionalLight();

    /// @brief Удаляет точечный источник освещения.
    /// @param light точечный источник освещения
    /// @return true если удаление прошло успешно, иначе false
    bool RemovePointLight(const MString& name, PointLight& light);

    /// @brief Удаляет сетку со сцены.
    /// @param m сетка
    /// @return true если удаление прошло успешно, иначе false
    bool RemoveMesh(const char* name);

    /// @brief Удвляет скайбокс со сцены.
    /// @param sb скайбокс
    /// @return true если удаление прошло успешно, иначе false
    bool RemoveSkybox(const char* name);

    /// @brief Удаляет ландшафт из сцены
    /// @param name название ландшафта, который нужно удалить
    /// @return true если удаление прошло успешно, иначе false
    bool RemoveTerrain(const char* name);

    bool Raycast(const struct Ray& ray, struct RaycastResult& OutResult);

    bool DebugRenderDataQuery(/*u32& DataCount, */DArray<GeometryRenderData>* DebugGeometries);
    bool MeshRenderDataQuery(const Frustum& f, FVec3 center, FrameData& rFrameData, DArray<GeometryRenderData>& OutGeometries);
    bool MeshRenderDataQueryFromLine(FVec3 direction, FVec3 center, f32 radius, FrameData& rFrameData, DArray<GeometryRenderData>& OutGeometries);

    bool TerrainRenderDataQuery(const Frustum& f, FVec3 center, FrameData& rFrameData, DArray<GeometryRenderData>& OutTerrainGeometries);
    bool TerrainRenderDataQueryFromLine(FVec3 direction, FVec3 center, f32 radius, FrameData& rFrameData, DArray<GeometryRenderData>& OutTerrainGeometries);
private:
    static inline u32 GlobalSceneID;

    void ActualUnload();
};
