#include "scene.h"
#include "core/console.h"
#include "core/frame_data.h"
#include "core/systems_manager.h"
#include "math/frustrum.h"
#include "math/geometry_utils.h"
#include "resources/skybox.h"
#include "resources/debug/debug_box3d.h"
#include "resources/debug/debug_line3d.h"
#include "renderer/renderer_types.h"
#include "systems/camera_system.h"
#include "systems/light_system.h"
#include "systems/resource_system.h"
#include "systems/xform_system.h"
#include "utils/sort.h"

struct SceneDebugData {
    DebugBox3D box;
    DebugLine3D line;

    void *operator new(u64 size) { return MemorySystem::Allocate(size, Memory::Resource); }
    void operator delete(void *ptr, u64 size) { MemorySystem::Free(ptr, size, Memory::Resource); }
};

/// @brief Частная структура, используемая для сортировки геометрии по расстоянию от камеры.
struct GeometryDistance {
    /// @brief Данные рендеринга геометрии.
    GeometryRenderData g;
    /// @brief Расстояние от камеры.
    f32 distance;
};

static i32 GeometryRenderDataCompare(void* a, void* b) {
    auto _a = (GeometryRenderData*)a;
    auto _b = (GeometryRenderData*)b;
    if (!_a->material || !_b->material) {
        return 0;  // Не сортируйте недопустимые записи.
    }
    return _a->material->id - _b->material->id;
}

static i32 GeometryDistanceCompare(void* a, void* b) {
    auto _a = (GeometryDistance*)a;
    auto _b = (GeometryDistance*)b;
    if (_a->distance > _b->distance) {
        return 1;
    } else if (_a->distance < _b->distance) {
        return -1;
    }
    return 0;
}

bool Scene::Create(SceneFlags flags, SceneConfig *config)
{
    this->flags = flags;
    enabled = false;
    state = ResourceState::Uninitialized;
    id = ++GlobalSceneID;

    // Внутренние «списки» объектов, доступных для отрисовки.
    {
        DirLights    = DArray<DirectionalLight>(2);
        PointLights = DArray<PointLight>(2);
        meshes      = DArray<Mesh>(2);
        terrains    = DArray<Terrain>(2);
        skyboxes    = DArray<Skybox>(2);
    
        // Внутренние списки вложений.
        MeshAttachments                   = DArray<SceneAttachment>(2);
        MeshAttachmentIndices             = DArray<u32>(2);
        TerrainAttachments                = DArray<SceneAttachment>(2);
        TerrainAttachmentIndices          = DArray<u32>(2);
        SkyboxAttachments                 = DArray<SceneAttachment>(2);
        SkyboxAttachmentIndices           = DArray<u32>(2);
        DirectionalLightAttachments       = DArray<SceneAttachment>(2);
        DirectionalLightAttachmentIndices = DArray<u32>(2);
        PointLightAtachments              = DArray<SceneAttachment>(2);
        PointLightAttachmentIndices       = DArray<u32>(2);
    }

    bool IsReadonly = ((flags & (u32)SceneFlag::Readonly) != 0);
    if (IsReadonly) {
        MeshMetadata    = DArray<SceneStaticMeshMetadata>(2);
        TerrainMetadata = DArray<SceneTerrainMetadata>(2);
        SkyboxMetadata =  DArray<SceneSkyboxMetadata>(2);
    }

    // ЗАДАЧА: Не сохранять конфигурацию после завершения загрузки сцены. Удалять конфигурацию, как только загрузка будет завершена.
    if (config) {
        this->config = new SceneConfig((SceneConfig&&)*config);
    }

    DebugGrid::Config GridConfig {
        .name = "debug_grid",
        .orientation = DebugGrid::Orientation::XZ,
        .TileCountDim0 = 100,
        .TileCountDim1 = 100,
        .TileScale = 1.F,
        .UseThirdAxis = true
    };

    grid = DebugGrid(GridConfig);

    return true;
}

bool Scene::Destroy()
{
    return true;
}

void Scene::NodeInitialize(Handle ParentHandle, SceneNodeConfig &NodeConfig)
{
    bool IsReadonly = ((flags & (u32)SceneFlag::Readonly) != 0);

    // Получите преобразование (xform), если оно настроено.
    auto XformSys = SystemsManager::GetXformSystem();
    Handle XformHandle;
    if (NodeConfig.xform) { 
        XformHandle = XformSys->XformCreate(NodeConfig.xform->position, NodeConfig.xform->rotation, NodeConfig.xform->scale);
    } else {
        XformHandle = Handle();
    }

    // Добавить узел в иерархию.
    Handle NodeHandle = hierarchy.AddChild(ParentHandle, XformHandle);

    if (!IsReadonly) {
        NodeMetadataEnsureAllocated(NodeHandle.HandleIndex);
        if (NodeConfig.name) {
            SceneNodeMetadata& m = NodeMetadata[NodeHandle.HandleIndex];
            m.id = NodeHandle.HandleIndex;
            m.name = (MString&&)NodeConfig.name;
        }
    }
    // ЗАДАЧА: При необходимости сделайте то же самое для вложений.

    // Обработать конфигурации привязки.
    if (NodeConfig.attachments) {
        u32 AttachmentCount = NodeConfig.attachments.Length();
        for (u32 i = 0; i < AttachmentCount; ++i) {
            SceneNodeAttachmentConfig& AttachmentConfig = NodeConfig.attachments[i];
            SceneNodeAttachmentType AttachmentType = AttachmentConfig.type;
            switch (AttachmentType) {
            default:
            case SceneNodeAttachmentType::Unknown:
                MERROR("В конфигурации обнаружен тип вложения, который не удалось распознать. Это вложение будет проигнорировано.");
                continue;
            case SceneNodeAttachmentType::Static_Mesh: {
                auto TypedAttachmentConfig = (SceneNodeAttachmentStaticMesh*)AttachmentConfig.AttachmentData;

                if (!TypedAttachmentConfig->ResourceName) {
                    MWARN("Некорректная конфигурация меша: требуется указать resource_name.");
                    return;
                }

                // Создать конфигурацию меша, затем создать сам меш.
                MeshConfig NewMeshConfig {};
                NewMeshConfig.ResourceName = TypedAttachmentConfig->ResourceName;
                Mesh NewMesh {};
                if (!NewMesh.Create(NewMeshConfig)) {
                    MERROR("Не удалось создать новый меш в сцене.");
                    return;
                }

                if (!NewMesh.Initialize()) {
                    MERROR("Не удалось инициализировать статический меш.");
                    return;
                } else {
                    // Найти свободный слот для статического меша и занять его либо добавить новый.
                    u32 ResourceIndex = INVALID::ID;
                    u32 count = meshes.Length();
                    for (u32 i = 0; i < count; ++i) {
                        if (meshes[i].state == ResourceState::Undefined) {
                            // Слот найден — использовать его.
                            ResourceIndex = i;
                            meshes[i] = NewMesh;
                            MeshAttachments[i].ResourceHandle = Handle(ResourceIndex);
                            MeshAttachments[i].HierarchyNodeHandle = NodeHandle;
                            MeshAttachments[i].AttachmentType = SceneNodeAttachmentType::Static_Mesh;
                            MeshAttachmentIndices[i] = ResourceIndex;
                            // В режиме редактирования сохранить метаданные.
                            if (!IsReadonly) {
                                MeshMetadata[i].ResourceName = TypedAttachmentConfig->ResourceName;
                            }
                            break;
                        }
                    }
                    if (ResourceIndex == INVALID::ID) {
                        meshes.PushBack(NewMesh);
                        ResourceIndex = count;
                        MeshAttachmentIndices.PushBack(ResourceIndex);
                        SceneAttachment& MeshAttachment = MeshAttachments.Acquire();
                        MeshAttachment.ResourceHandle = Handle(ResourceIndex);
                        MeshAttachment.HierarchyNodeHandle = NodeHandle;
                        MeshAttachment.AttachmentType = SceneNodeAttachmentType::Static_Mesh;
                        // В режиме редактирования сохранить метаданные.
                        if (!IsReadonly) {
                            SceneStaticMeshMetadata& NewMeshMetadata = MeshMetadata.Acquire();
                            NewMeshMetadata.ResourceName = TypedAttachmentConfig->ResourceName;
                        }
                    }
                }
            } break;
            case SceneNodeAttachmentType::Terrain: {
                auto TypedAttachment = (SceneNodeAttachmentTerrain*)AttachmentConfig.AttachmentData;

                if (!TypedAttachment->ResourceName) {
                    MWARN("Некорректная конфигурация ландшафта: требуется указать ResourceName.");
                    return;
                }

                Terrain::Config NewTerrainConfig {
                    .name = TypedAttachment->name,
                    .ResourceName = TypedAttachment->ResourceName
                };
                Terrain NewTerrain {};
                if (!NewTerrain.Create(NewTerrainConfig)) {
                    MWARN("Не удалось загрузить ландшафт.");
                    return;
                }

                if (!NewTerrain.Initialize()) {
                    MERROR("Не удалось инициализировать ландшафт.");
                    return;
                } else {
                    // Найти свободный слот для статического ландшафта и занять его либо добавить новый.
                    u32 index = INVALID::ID;
                    u32 count = terrains.Length();
                    for (u32 i = 0; i < count; ++i) {
                        if (terrains[i].state == ResourceState::Undefined) {
                            // Слот найден — использовать его.
                            index = i;
                            terrains[i] = NewTerrain;
                            TerrainAttachments[i].ResourceHandle = Handle(index);
                            TerrainAttachments[i].HierarchyNodeHandle = NodeHandle;
                            TerrainAttachments[i].AttachmentType = SceneNodeAttachmentType::Terrain;
                            TerrainAttachmentIndices[i] = index;
                            // В режиме редактирования сохранить метаданные.
                            if (!IsReadonly) {
                                TerrainMetadata[i].ResourceName = TypedAttachment->ResourceName;
                                TerrainMetadata[i].name = TypedAttachment->name;
                            }
                            break;
                        }
                    }
                    if (index == INVALID::ID) {
                        terrains.PushBack(NewTerrain);
                        index = count;
                        TerrainAttachmentIndices.PushBack(index);
                        SceneAttachment& TerrainAttachment = TerrainAttachments.Acquire();
                        TerrainAttachment.ResourceHandle = Handle(index);
                        TerrainAttachment.HierarchyNodeHandle = NodeHandle;
                        TerrainAttachment.AttachmentType = SceneNodeAttachmentType::Terrain;
                        // В режиме редактирования сохранить метаданные.
                        if (!IsReadonly) {
                            SceneTerrainMetadata& NewTerrainMetadata  = TerrainMetadata.Acquire();
                            NewTerrainMetadata.ResourceName = TypedAttachment->ResourceName;
                            NewTerrainMetadata.name = TypedAttachment->name;
                        }
                    }
                }
            } break;
            case SceneNodeAttachmentType::Skybox: {
                auto TypedAttachment = (SceneNodeAttachmentSkybox*)AttachmentConfig.AttachmentData;

                // Создайте конфигурацию скайбокса и используйте её для создания самого скайбокса.
                Skybox::Config sbConfig {
                    .CubemapName = TypedAttachment->CubemapName
                };
                Skybox skybox;
                if (!skybox.Create(sbConfig)) {
                    MWARN("Не удалось создать скайбокс.");
                }

                // Инициализируйте скайбокс.
                if (!skybox.Initialize()) {
                    MERROR("Не удалось инициализировать скайбокс. Подробности см. в логах.");
                } else {
                    // Найдите свободный слот для скайбокса и займите его, либо добавьте новый.
                    u32 index = INVALID::ID;
                    u32 SkyboxCount = skyboxes.Length();
                    for (u32 i = 0; i < SkyboxCount; ++i) {
                        if (skyboxes[i].state == ResourceState::Undefined) {
                            // Нашли свободное место — используйте его.
                            index = i;
                            skyboxes[i] = skybox;
                            SkyboxAttachments[i].ResourceHandle = Handle(index);
                            SkyboxAttachments[i].HierarchyNodeHandle = NodeHandle;
                            SkyboxAttachments[i].AttachmentType = SceneNodeAttachmentType::Skybox;
                            SkyboxAttachmentIndices[i] = index;
                            // В режиме «редактирования» сохраняйте метаданные.
                            if (!IsReadonly) {
                                SkyboxMetadata[i].CubemapName = TypedAttachment->CubemapName;
                            }
                            break;
                        }
                    }
                    if (index == INVALID::ID) {
                        skyboxes.PushBack(skybox);
                        index = SkyboxCount;
                        SkyboxAttachmentIndices.PushBack(index);
                        SceneAttachment& SkyboxAttachment = SkyboxAttachments.Acquire();
                        SkyboxAttachment.ResourceHandle = Handle(index);
                        SkyboxAttachment.HierarchyNodeHandle = NodeHandle;
                        SkyboxAttachment.AttachmentType = SceneNodeAttachmentType::Skybox;
                        // Для режима «редактирование» сохраняйте метаданные.
                        if (!IsReadonly) {
                            SceneSkyboxMetadata& NewSkyboxMetadata = SkyboxMetadata.Acquire();
                            NewSkyboxMetadata.CubemapName = TypedAttachment->CubemapName;
                        }
                    }
                }
            } break; 
            case SceneNodeAttachmentType::Directional_Light: {
                auto TypedAttachment = (SceneNodeAttachmentDirectionalLight*)AttachmentConfig.AttachmentData;

                // Добавьте отладочные данные и инициализируйте их.
                auto debug = new SceneDebugData();
                DirectionalLight NewDirLight {
                    // ЗАДАЧА: name?
                    // .name = TypedAttachment.name
                    .data = {
                        .colour             = TypedAttachment->colour,
                        .direction          = TypedAttachment->direction,
                        .ShadowDistance     = TypedAttachment->ShadowDistance,
                        .ShadowFadeDistance = TypedAttachment->ShadowFadeDistance,
                        .ShadowSplitMult    = TypedAttachment->ShadowSplitMult
                    },
                    .DebugData = debug
                };

                // Сгенерируйте точки линии на основе направления света.
                // Первая точка всегда будет находиться в начале координат сцены.
                FVec3 point_0 = FVec3(); 
                FVec3 point_1 = Normalize(FVec3(NewDirLight.data.direction)) * -1.F;

                if (!debug->line.Create(point_0, point_1, Handle())) {
                    MERROR("Не удалось создать отладочную линию для направленного источника света.");
                }
                if (!debug->line.Initialize()) {
                    MERROR("Не удалось создать отладочную линию для направленного источника света.");
                } else {
                    // Найдите свободный слот для скайбокса и займите его, либо добавьте новый.
                    u32 index = INVALID::ID;
                    u32 DirectionalLightCount = DirLights.Length();
                    for (u32 i = 0; i < DirectionalLightCount; ++i) {
                        if (DirLights[i].generation == INVALID::ID) {
                            // Найдено свободное место — используйте его.
                            index = i;
                            DirLights[i] = NewDirLight;
                            DirectionalLightAttachments[i].ResourceHandle = Handle(index);
                            DirectionalLightAttachments[i].HierarchyNodeHandle = NodeHandle;
                            DirectionalLightAttachments[i].AttachmentType = SceneNodeAttachmentType::Directional_Light;
                            DirectionalLightAttachmentIndices[i] = index;
                            break;
                        }
                    }
                    if (index == INVALID::ID) {
                        DirLights.PushBack(NewDirLight);
                        index = DirectionalLightCount;
                        DirectionalLightAttachmentIndices.PushBack(index);
                        SceneAttachment& DirectionalLightAttachment = DirectionalLightAttachments.Acquire();
                        DirectionalLightAttachment.ResourceHandle = Handle(index);
                        DirectionalLightAttachment.HierarchyNodeHandle = NodeHandle;
                        DirectionalLightAttachment.AttachmentType = SceneNodeAttachmentType::Directional_Light;
                    }
                }
            } break;
            case SceneNodeAttachmentType::Point_Light: {
                auto TypedAttachment = (SceneNodeAttachmentPointLight*)AttachmentConfig.AttachmentData;

                // Добавьте отладочные данные и инициализируйте их.
                auto debug = new SceneDebugData();
                PointLight NewLight {
                    // ЗАДАЧА: name?
                    // NewLight.name = TypedAttachment->name,
                    .data = {
                        .colour = TypedAttachment->colour,
                        // Задайте базовую позицию (а не мировую); мировая позиция будет вычислена при обновлении.
                        .position = TypedAttachment->position,
                        .ConstantF = TypedAttachment->ConstantF,
                        .linear = TypedAttachment->linear,
                        .quadratic = TypedAttachment->quadratic
                    },
                    .DebugData = debug
                };

                debug->box = DebugBox3D(0.2F);
                XformSys->SetPosition(debug->box.xform, NewLight.data.position);

                if (!debug->box.Initialize()) {
                    MERROR("Не удалось создать отладочный бокс для точечного источника света.");
                } else {
                    // Найти свободный слот для скайбокса и занять его либо добавить новый.
                    u32 index = INVALID::ID;
                    u32 PointLightCount = PointLights.Length();
                    for (u32 i = 0; i < PointLightCount; ++i) {
                        if (PointLights[i].generation == INVALID::ID) {
                            // Слот найден, используем его.
                            index = i;
                            PointLights[i] = NewLight;
                            PointLightAtachments[i].ResourceHandle = Handle(index);
                            PointLightAtachments[i].HierarchyNodeHandle = NodeHandle;
                            PointLightAtachments[i].AttachmentType = SceneNodeAttachmentType::Point_Light;
                            PointLightAttachmentIndices[i] = index;
                            break;
                        }
                    }
                    if (index == INVALID::ID) {
                        PointLights.PushBack(NewLight);
                        index = PointLightCount;
                        PointLightAttachmentIndices.PushBack(index);
                        SceneAttachment& PointLightAttachment = PointLightAtachments.Acquire();
                        PointLightAttachment.ResourceHandle = Handle(index);
                        PointLightAttachment.HierarchyNodeHandle = NodeHandle;
                        PointLightAttachment.AttachmentType = SceneNodeAttachmentType::Point_Light;
                    }
                }
            } break;
            }
        }
    }

    // Обрабатывать детей.
    if (NodeConfig.children) {
        u32 ChildCount = NodeConfig.children.Length();
        for (u32 i = 0; i < ChildCount; ++i) {
            NodeInitialize(NodeHandle, NodeConfig.children[i]);
        }
    }
}

bool Scene::Initialize()
{
    // Конфигурация процесса и иерархия настройки.
    if (config) {
        if (config->name) { name = (MString&&)config->name; }
        if (config->description) { description = (MString&&)config->description; }

        if (config->nodes) {
            u32 NodeCount = config->nodes.Length();
            // Некорректный дескриптор означает отсутствие родительского элемента, что верно для корневых узлов.
            Handle InvalidHandle;
            for (u32 i = 0; i < NodeCount; i++) NodeInitialize(InvalidHandle, config->nodes[i]);
        }
    }
    // Обновите состояние, чтобы показать, что сцена инициализирована.
    state = ResourceState::Initialized;

    return true;
}

bool Scene::Load()
{
    // Обновите состояние, чтобы показать, что сцена в данный момент загружается.
    state = ResourceState::Loading;

    // Зарегистрируйтесь в консоли.
    Console::ObjectRegister   ("Scene", this, Console::ObjectType::UINT32);
    Console::ObjectAddProperty("Scene", "id", &id, Console::ObjectType::UINT32);

    // Загрузка скайбоксов
    if (skyboxes) {
        u32 sCount = skyboxes.Length();
        for (u32 i = 0; i < sCount; i++) {
            if (!skyboxes[i].Load()) {
                MERROR("Не удалось загрузить Skybox.");
            }   
        }
    }

    // Загрузка статичных сеток(мешей)
    if (meshes) {
        u32 mCount = meshes.Length();
        for (u32 i = 0; i < mCount; ++i) {
            if (!meshes[i].Load()) {
                MERROR("Не удалось загрузить Mesh.");
                return false;
            }
        }
    }

    // Загрузка ландшафтов
    if (terrains) {
        u32 tCount = terrains.Length();
        for (u32 i = 0; i < tCount; ++i) {
            if (!terrains[i].Load()) {
                MERROR("Не удалось загрузить ландшафт.");
            }
        }
    }

    // Отладочная сетка.
    if (!grid.Load()) {
        return false;
    }

    auto lightSys = (LightSystem*)SystemsManager::GetState(SystemsManager::Light);
    if (DirLights) {
        u32 dlCount = DirLights.Length();
        for (u32 i = 0; i < dlCount; i++) {
            DirectionalLight& DirLight = DirLights[i];
            if (!lightSys->AddDirectional(&DirLight)) {
                MWARN("Не удалось добавить направленный свет в систему освещения.");
            } else {
                if (DirLight.DebugData) {
                    auto debug = (SceneDebugData*)DirLight.DebugData;
                    if (!debug->line.Load()) {
                        MERROR("Не удалозь загрузить отладочные линии.");
                        MemorySystem::Free(DirLight.DebugData, sizeof(SceneDebugData), Memory::Resource);
                        DirLight.DebugData = nullptr;
                    }
                }
            }
        }        
    }

    u32 plCount = PointLights.Length();
    for (u32 i = 0; i < plCount; ++i) {
        if (!lightSys->AddPoint(&PointLights[i])) {
            MWARN("Не удалось добавить точечный источник света в систему освещения.");
        } else {
            // Загрузите отладочные данные, если они были настроены.
            auto debug = (SceneDebugData*)PointLights[i].DebugData;
            if (!debug->box.Load()) {
                MERROR("Не удалось загрузить отладочное поле.");
                MemorySystem::Free(PointLights[i].DebugData, sizeof(SceneDebugData), Memory::Resource);
                PointLights[i].DebugData = nullptr;
            }
        }
    }

    // Обновите состояние, чтобы показать, что сцена полностью загружена.
    state = ResourceState::Loaded;

    return true;
}

bool Scene::Unload(bool immediate)
{
    // Обновите состояние, чтобы показать, что сцена в данный момент выгружается.
    state = ResourceState::Unloading;
    if (immediate) {
        ActualUnload();
        state = ResourceState::Unloaded;
        return true;
    }

    return true;
}

bool Scene::Update(const FrameData &rFrameData)
{
    if (state == ResourceState::Unloading) {
        ActualUnload();
        state = ResourceState::Unloaded;
        return true;
    }

    if (state >= ResourceState::Loaded) {
        hierarchy.Update(rFrameData);
        
        if (DirLights) {
            u32 dlCount = DirLights.Length();
            for (u64 i = 0; i < dlCount; i++) {
                // ЗАДАЧА: Обновите направленный свет, если он изменился.
                DirectionalLight& DirLight = DirLights[i];
                if (DirLight.generation != INVALID::ID && DirLight.DebugData) {
                    auto debug = (SceneDebugData*)DirLight.DebugData;
                    if (debug->line.geometry.generation != INVALID::U16ID) {
                        // Обновите цвет. ПРИМЕЧАНИЕ: выполнение этого в каждом кадре может быть затратным, если нам придется постоянно перезагружать геометрию.
                        // ЗАДАЧА: Возможно, есть другой способ сделать это, например, шейдер, который использует униформу для цвета?
                        debug->line.SetColour(DirLight.data.colour);
                    }
                }
            }
        }

        auto XformSys = SystemsManager::GetXformSystem();
        // Обновите отладочные блоки точечного света.
        u32 PointLightCount = PointLights.Length();
        for (u32 i = 0; i < PointLightCount; ++i) {
            // Обновите позицию точечного источника света (его положение в мировом пространстве) с учётом преобразования узла, которому он принадлежит.
            SceneAttachment& plAttachment = PointLightAtachments[PointLightAttachmentIndices[i]];
            Handle XformHandle = hierarchy.XformHandles[plAttachment.HierarchyNodeHandle.HandleIndex];

            Matrix4D world = !XformHandle.IsInvalid() ? 
            XformSys->GetWorld(XformHandle) 
            // ЗАДАЧА: пройти по дереву, чтобы попытаться найти узел-предок, у которого есть преобразование (transform).
            : Matrix4D::MakeIdentity();

            FVec4& plPos = PointLights[i].data.position;
            // Вычислить мировые координаты точечного источника света.
            // pLight.data.position *= world;
            // ЗАДАЧА: метод ниже работает, а тот, что выше — нет. Но почему?
            // FVec3 pos { pLight.data.position };
            plPos = FVec4(VectorTransform(plPos, 1.F, world), 1.F);

            // Обновление информации в отладочном окне.
            if (PointLights[i].DebugData) {
                auto debug = (SceneDebugData*)PointLights[i].DebugData;
                if (debug->box.geometry.generation != INVALID::U16ID) {
            
                    // Обновите преобразование.
                    XformSys->SetPosition(debug->box.xform, plPos);

                    // Обновите цвет. ПРИМЕЧАНИЕ: выполнение этого в каждом кадре может быть затратным, если нам придется постоянно перезагружать геометрию.
                    // ЗАДАЧА: Возможно, есть другой способ сделать это, например, шейдер, который использует униформу для цвета?
                    debug->box.SetColour(PointLights[i].data.colour);
                }
            }
        }

        // Проверьте сетки, чтобы узнать, есть ли у них отладочные данные. 
        // Если нет, добавьте их здесь и инициализируйте/загрузите их.
        // Это делается здесь, потому что загрузка сеток многопоточная 
        // и может быть еще недоступна, даже если объект присутствует в сцене.
        u32 MeshCount = meshes.Length();
        for (u32 i = 0; i < MeshCount; ++i) {
            Mesh& mesh = meshes[i];
            if (mesh.generation == INVALID::U8ID) { continue; }
            if (!mesh.DebugData) {
                SceneDebugData* debug = new SceneDebugData();
                mesh.DebugData = debug;

                if (!(debug->box = DebugBox3D(0.2F))) { // FVec3(0.2F, 0.2F, 0.2F)
                    MERROR("Не удалось создать отладочный блок для сетки '%s'.", mesh.name.c_str());
                } else {
                    // Найти вложение, чтобы получить дескриптор преобразования (xform handle) и установить его в качестве родительского элемента.
                    SceneAttachment& attachment = MeshAttachments[i];
                    Handle XformHamdle = hierarchy.XformHandles[attachment.HierarchyNodeHandle.HandleIndex];
                    // Поскольку отладочные объекты фактически не добавляются в иерархию и не прикрепляются к другим элементам, 
                    // необходимо вручную обновлять их преобразование (xform), используя в качестве родительского преобразование узла в мировом пространстве.
                    XformSys->CalculateLocal(debug->box.xform);
                    const Matrix4D& local = XformSys->GetLocal(debug->box.xform);
                    const Matrix4D& ParentWorld = XformSys->GetWorld(XformHamdle);
                    Matrix4D model = local * ParentWorld;
                    XformSys->SetWorld(debug->box.xform, model);

                    if (!debug->box.Initialize()) {
                        MERROR("Не удалось инициализировать отладочный блок.");
                        delete (SceneDebugData*)mesh.DebugData;
                        mesh.DebugData = nullptr;
                        continue;
                    }

                    if (!debug->box.Load()) {
                        MERROR("Не удалось загрузить отладочный блок.");
                        delete (SceneDebugData*)mesh.DebugData;
                        mesh.DebugData = nullptr;
                    }

                    // Обновите экстенты.
                    debug->box.SetColour(FVec4(0.F, 1.F, 0.F, 1.F));
                    debug->box.SetExtents(mesh.extents);
                }
            }
        }
    }

    return true;
}

void Scene::RenderFramePrepare(const FrameData &rFrameData)
{
    if (state >= State::Loaded) {
        if (DirLight && DirLight->DebugData) {
            auto debug = (SceneDebugData*)DirLight->DebugData;
            debug->line.RenderFramePrepare(rFrameData);
        }

        // Обновить отладочные рамки точечных источников света.
        u32 PointLightCount = PointLights.Length();
        for (u32 i = 0; i < PointLightCount; ++i) {
            if (PointLights[i].DebugData) {
                auto debug = (SceneDebugData*)PointLights[i].DebugData;
                debug->box.RenderFramePrepare(rFrameData);
            }
        }

        // Проверьте меши на наличие отладочных данных.
        u32 MeshCount = meshes.Length();
        for (u32 i = 0; i < MeshCount; ++i) {
            Mesh& mesh = meshes[i];
            if (mesh.generation == INVALID::U8ID) {
                continue;
            }
            if (mesh.DebugData) {
                auto debug = (SceneDebugData*)mesh.DebugData;
                debug->box.RenderFramePrepare(rFrameData);
            }
        }
    }
}

void Scene::UpdateLODfromViewPosition(FVec3 ViewPosition, f32 NearClip, f32 FarClip, const FrameData &rFrameData)
{
    if (state >= State::Loaded) {
    u32 TerrainCount = terrains.Length();
        for (u32 i = 0; i < TerrainCount; ++i) {
            Terrain& terrain = terrains[i];

            Matrix4D model = terrain.xform.GetWorld();

            // Рассчитайте разбиения LOD на основе диапазона отсечения.
            f32 range = FarClip - NearClip;

            // Расстояние первого разделения всегда равно 0.
            f32 *splits = (f32*)rFrameData.FrameAllocator->Allocate(sizeof(f32) * (terrain.LODcount + 1));
            splits[0] = 0.F;
            for (u32 l = 0; l < terrain.LODcount; ++l) {
                f32 pct = (l + 1) / (f32)terrain.LODcount;
                // Just do linear splits for now.
                splits[l + 1] = (NearClip + range) * pct;
            }

            // Рассчитайте уровни детализации (LOD) для фрагментов (чанков) в зависимости от расстояния до позиции камеры.
            for (u32 c = 0; c < terrain.ChunkCount; c++) {
                Terrain::Chunk& chunk = terrain.chunks[c];

                // Выполните перенос/масштабирование центра.
                FVec3 gCenter = chunk.center * model;

                // Проверьте расстояние до фрагмента.
                f32 DistToChunk = Distance(ViewPosition, gCenter);
                u8 lod = INVALID::U8ID;
                for (u8 l = 0; l < terrain.LODcount; ++l) {
                    // Если речь идёт об интервале между этим и следующим разбиением, то следует использовать именно этот LOD.
                    if (DistToChunk >= splits[l] && DistToChunk <= splits[l + 1]) {
                        lod = l;
                        break;
                    }
                }
                // Предусмотрите обработку чанков, находящихся за пределами усеченной пирамиды видимости.
                if (lod == INVALID::U8ID) {
                    lod = terrain.LODcount - 1;
                }

                chunk.CurrentLOD = lod;
            }
        }
    }
}

bool Scene::AddDirectionalLight(const char* name, DirectionalLight &light)
{
    auto lightSys = (LightSystem*)SystemsManager::GetState(SystemsManager::Light);
    if (DirLight) {
        // ЗАДАЧА: Выполните необходимую выгрузку ресурсов.
        lightSys->RemoveDirectional(DirLight);

        if (DirLight->DebugData) {
            auto debug = (SceneDebugData*)DirLight->DebugData;

            debug->line.Unload();
            debug->line.Destroy();

            // ПРИМЕЧАНИЕ: здесь нельзя освобождать, если нет света, так как он будет снова использован ниже.
            // if (!light) {
                // MemorySystem::Free(DirLight->DebugData, sizeof(SimpleSceneDebugData), Memory::Resource);
                // DirLight->DebugData = nullptr;
            // }
        }
    }

    DirLight = &light;

    if (DirLight) {
        if (!lightSys->AddDirectional(&light)) {
            MERROR("SimpleScene::AddDirectionalLight - не удалось добавить направленный свет в систему освещения.");
            return false;
        }

        // Добавьте линии, указывающие направление света.
        auto debug = (SceneDebugData*)DirLight->DebugData;

        // Создайте точки линии на основе направления света.
        // Первая точка всегда будет в начале координат сцены.
        FVec3 Point0 {};
        FVec3 Point1 = FVec3(DirLight->data.direction).Normalize() * -1.F;

        if (!(debug->line = DebugLine3D(Point0, Point1, nullptr))) {
            MERROR("Не удалось создать линию отладки для направленного света.");
        } else {
            if (state > State::Initialized) {
                if (!debug->line.Initialize()) {
                    MERROR("Не удалось инициализировать линию отладки.");
                    MemorySystem::Free(light.DebugData, sizeof(SceneDebugData), Memory::Resource);
                    light.DebugData = nullptr;
                    return false;
                }
            }

            if (state >=  State::Loaded) {
                if (!debug->line.Load()) {
                    MERROR("Неудалось загрузить отладочную линию.");
                    MemorySystem::Free(light.DebugData, sizeof(SceneDebugData), Memory::Resource);
                    light.DebugData = nullptr;
                }
            }
        }
    }

    

    return true;
}

bool Scene::AddPointLight(const char* name, PointLight &light)
{
    if (!((LightSystem*)SystemsManager::GetState(SystemsManager::Light))->AddPoint(&light)) {
        MERROR("Не удалось добавить точечный источник света в сцену (сбой добавления системы освещения, проверьте журналы).");
        return false;
    }

    light.DebugData = MemorySystem::Allocate(sizeof(SceneDebugData), Memory::Resource, true);
    auto debug = (SceneDebugData*)light.DebugData;

    if (!(debug->box = DebugBox3D(0.2F, nullptr))) {
        MERROR("Не удалось создать отладочное поле для направленного света.");
    } else {
        debug->box.xform.SetPosition(light.data.position);

        if (state > State::Initialized) {
            if (!debug->box.Initialize()) {
                MERROR("не удалось инициализировать отладочное поле.");
                MemorySystem::Free(light.DebugData, sizeof(SceneDebugData), Memory::Resource);
                light.DebugData = nullptr;
                return false;
            }
        }

        if (state >= State::Loaded) {
            if (!debug->box.Load()) {
                MERROR("не удалось загрузить отладочное поле.");
                MemorySystem::Free(light.DebugData, sizeof(SceneDebugData), Memory::Resource);
                light.DebugData = nullptr;
            }
        }
    }

    PointLights.PushBack(light);

    return true;
}

bool Scene::AddMesh(const char* name, Mesh &m)
{
    if (state > State::Initialized) {
        if (!m.Initialize()) {
            MERROR("Сетка не инициализировалась.");
            return false;
        }
    }

    if (state >= State::Loaded) {
        if (!m.Initialize()) {
            MERROR("Сетка не загрузилась.");
            return false;
        }
    }

    meshes.PushBack(m);

    return true;
}

bool Scene::AddSkybox(const char* name, Skybox &sb)
{
    // ЗАДАЧА: если он уже существует, нужно ли что-то с ним делать?
    this->skybox = &sb;
    if (state > State::Initialized) {
        if (!sb.Initialize()) {
            MERROR("Skybox не удалось инициализировать.");
            this->skybox = nullptr;
            return false;
        }
    }

    if (state >= State::Loaded) {
        if (!sb.Load()) {
            MERROR("Skybox не удалось загрузить.");
            this->skybox = nullptr;
            return false;
        }
    }

    return true;
}

bool Scene::AddTerrain(const char *name, Terrain &terrain)
{

    if (state > Scene::State::Initialized) {
        if (!terrain.Initialize()) {
            MERROR("Не удалось инициализировать ландшафт.");
            return false;
        }
    }

    if (state >= Scene::State::Loaded) {
        if (!terrain.Load()) {
            MERROR("Не удалось загрузить ландшафт.");
            return false;
        }
    }

    terrains.PushBack(terrain);

    return true;
}

DirectionalLight *Scene::GetDirectionalLight(const char *name)
{
    return DirLight;
}

PointLight *Scene::GetPointLight(const char *name)
{
    const u32 pLightCount = PointLights.Length();
    for (u32 i = 0; i < pLightCount; i++) {
        if (PointLights[i].name == name) {
            return &PointLights[i];
        }
    }

    MWARN("Простая сцена не содержит точечный источник света с именем «%s».", name);
    return nullptr;
}

Mesh *Scene::GetMesh(const MString &name)
{
    const u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; i++) {
        if (meshes[i].name == name) {
            return &meshes[i];
        }
    }
    
    MWARN("Простая сцена не содержит сетку с именем «%s».", name.c_str());
    return nullptr;
}

Skybox *Scene::GetSkybox(const char *name)
{
    return skybox;
}

Terrain *Scene::GetTerrain(const char *name)
{
    if (!name)
        return nullptr;

    const u32 length = terrains.Length();
    for (u32 i = 0; i < length; ++i) {
        if (name == terrains[i].name) {
            return &terrains[i];
        }
    }

    MWARN("Простая сцена не содержит ландшафт под названием «%s».", name);
    return nullptr;
}

Transform *Scene::GetTransform(Identifier UniqueID)
{
    const u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; ++i) {
        auto& mesh = meshes[i];
        if (mesh.id == UniqueID) {
            return &mesh.transform;
        }
    }

    const u32 TerrainCount = terrains.Length();
    for (u32 i = 0; i < TerrainCount; ++i) {
        auto& terrain = terrains[i];
        if (terrain.id == UniqueID) {
            return &terrain.xform;
        }
    }

    return nullptr;
}

bool Scene::RemoveDirectionalLight()
{
    // if (!name) {
    //     return false;
    // }
    
    // if (light != DirLight) {
    //     MWARN("Невозможно удалить направленный свет из сцены, который не является частью сцены.");
    //     return false;
    // }

    if (!((LightSystem*)SystemsManager::GetState(SystemsManager::Light))->RemoveDirectional(DirLight)) {
        MERROR("Не удалось удалить направленный свет из системы освещения.");
        return false;
    } else {
        // Выгрузите отладку направленного света, если она существует.
        if (DirLight->DebugData) {
            auto debug = reinterpret_cast<SceneDebugData*>(DirLight->DebugData);

            debug->line.Unload();
            debug->line.Destroy();

            MemorySystem::Free(DirLight->DebugData, sizeof(SceneDebugData), Memory::Resource);
            DirLight->DebugData = nullptr;
        }
    }

    DirLight = nullptr;

    return true;
}

bool Scene::RemovePointLight(const MString& name, PointLight& light)
{
    if (!name) {
        return false;
    }

    auto lightSys = (LightSystem*)SystemsManager::GetState(SystemsManager::Light);
    const u32 LightCount = PointLights.Length();
    for (u32 i = 0; i < LightCount; ++i) {
        if (PointLights[i].name == light.name) {
            if (!lightSys->RemovePoint(&light)) {
                MERROR("Не удалось удалить точечный источник света из системы освещения.");
                return false;
            } else {
                // Уничтожьте отладочные данные, если они существуют.
                if (PointLights[i].DebugData) {
                    auto debug = reinterpret_cast<SceneDebugData*>(PointLights[i].DebugData);
                    debug->box.Unload();
                    debug->box.Destroy();
                    MemorySystem::Free(PointLights[i].DebugData, sizeof(SceneDebugData), Memory::Resource);
                    PointLights[i].DebugData = nullptr;
                }
            }

            PointLights.PopAt(i);

            return true;
        }
    }

    MERROR("Невозможно удалить точечный источник света из сцены, частью которой он не является.");
    return false;
}

bool Scene::RemoveMesh(const char* name)
{
    if (!name) {
        return false;
    }

    const u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; ++i) {
        if (meshes[i].name == name) {
            // Выгрузите все отладочные данные.
            if (meshes[i].DebugData) {
                auto debug = reinterpret_cast<SceneDebugData*>(meshes[i].DebugData);
            
                debug->box.Unload();
                debug->box.Destroy();
            
                MemorySystem::Free(meshes[i].DebugData, sizeof(SceneDebugData), Memory::Resource);
                meshes[i].DebugData = nullptr;
            }

            // Выгрузите саму сетку.
            if (!meshes[i].Unload()) {
                MERROR("Не удалось выгрузить сетку");
                return false;
            }

            meshes.PopAt(i);

            return true;
        }
    }

    MERROR("Невозможно удалить точечный источник света из сцены, частью которой он не является.");
    return false;
}

bool Scene::RemoveSkybox(const char* name)
{
    if (!name) {
        return false;
    }

    // ЗАДАЧА: имя?
    if (!skybox) {
        MWARN("Невозможно удалить скайбокс из сцены, частью которой он не является.");
        return false;
    }

    skybox = nullptr;

    return true;
}

bool Scene::RemoveTerrain(const char *name)
{
    if (!name)
        return false;

    const u32 TerrainCount = terrains.Length();
    for (u32 i = 0; i < TerrainCount; ++i) {
        if (terrains[i].name == name) {
            if (!terrains[i].Unload()) {
                MERROR("Не удалось выгрузить ландшафт");
                return false;
            }

            Terrain rubbish;
            terrains.PopAt(i);

            return true;
        }
    }

    MERROR("Невозможно удалить ландшафт из сцены, частью которой он не является.");
    return false;
}

bool Scene::Raycast(const Ray &ray, RaycastResult &OutResult)
{
    if (state < State::Loaded) {
        return false;
    }

    // Перебирайте сетки в сцене.
    // ЗАДАЧА: Это необходимо оптимизировать. Для ускорения процесса нам понадобится какое-то пространственное разбиение.
    // В противном случае сцена с тысячами объектов будет очень медленной!
    const u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; ++i) {
        auto& mesh = meshes[i];
        Matrix4D model = mesh.transform.GetWorld();
        f32 dist;
        if (Math::RaycastOrientedExtents(mesh.extents, model, ray, dist)) {
            // Hit

            RaycastHit hit;
            hit.distance = dist;
            hit.type = RaycastHit::Type::OBB;
            hit.position = ray.origin + ray.direction * hit.distance;
            hit.UniqueID = mesh.id;

            OutResult.hits.PushBack(hit);
        }
    }

    // Сортируем результаты по расстоянию.
    if (OutResult.hits) {
        bool swapped;
        const u32 length = OutResult.hits.Length();
        for (u32 i = 0; i < length - 1; ++i) {
            swapped = false;
            for (u32 j = 0; j < length - 1; ++j) {
                if (OutResult.hits[j].distance > OutResult.hits[j + 1].distance) {
                    MSWAP(RaycastHit, OutResult.hits[j], OutResult.hits[j + 1]);
                    swapped = true;
                }
            }

            // Если ни один из элементов не был перепутан, сортировка завершена.
            if (!swapped) {
                break;
            }
        }
    }

    return bool(OutResult.hits);
}

bool Scene::DebugRenderDataQuery(/*u32 &DataCount, */DArray<GeometryRenderData> *DebugGeometries)
{
    if (!DebugGeometries) {
        return false;
    }
    
    // ЗАДАЧА: Проверьте наличие сетки.
    {
        GeometryRenderData* dg = (*DebugGeometries).PushBack();
        dg->model    = Matrix4D::MakeIdentity();
        dg->CopyData(&grid.geometry);
        dg->UniqueID = INVALID::ID;
    }

    #pragma region Направленный свет.
    {
        if (DirLight && DirLight->DebugData) {
            auto debug = (SceneDebugData*)DirLight->DebugData;

            // Линия отладки 3D
            GeometryRenderData* dg = (*DebugGeometries).PushBack();
            dg->model    = debug->line.xform.GetWorld();
            dg->CopyData(&debug->line.geometry);
            dg->UniqueID = debug->line.id.UniqueID;
        }
    }
    #pragma endregion
    #pragma region Точечные источники света
    {
        const u32 PointLightCount = PointLights.Length();
        for (u32 i = 0; i < PointLightCount; ++i) {
            PointLight& PointLight = PointLights[i]; 
            if (PointLight.DebugData) {
                auto debug = (SceneDebugData*)PointLight.DebugData;

                // Поле отладки 3D
                GeometryRenderData* dg = (*DebugGeometries).PushBack();
                dg->model = debug->box.xform.GetWorld();
                dg->CopyData(&debug->box.geometry);
                dg->UniqueID = debug->box.id.UniqueID;
            }
        }
    }
    #pragma endregion
    #pragma region Фигуры отладки сетки
    {
        const u32 MeshCount = meshes.Length();
        for (u32 i = 0; i < MeshCount; ++i) {
            Mesh& mesh = meshes[i];
            if (mesh.DebugData) {
                auto debug = (SceneDebugData*)mesh.DebugData;

                // Поле отладки 3D
                GeometryRenderData* dg = (*DebugGeometries).PushBack();
                dg->model = debug->box.xform.GetWorld();
                dg->CopyData(&debug->box.geometry);
                dg->UniqueID = debug->box.id.UniqueID;
            }
        }
    }
    #pragma endregion
    return true;
}

bool Scene::MeshRenderDataQuery(const Frustum &f, FVec3 center, FrameData &rFrameData, DArray<GeometryRenderData> &OutGeometries)
{
    DArray<GeometryDistance> TransparentGeometries { AllocatorType::Temp };
    OutGeometries = DArray<GeometryRenderData>(rFrameData.FrameAllocator);

    u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; ++i) {
        Mesh& mesh = meshes[i];
        if (mesh.generation != INVALID::U8ID) {
            Matrix4D model = mesh.transform.GetWorld();
            bool WindingInverted = mesh.transform.determinant < 0;

            for (u32 j = 0; j < mesh.GeometryCount; ++j) {
                Geometry* g = mesh.geometries[j]; 

                // ЗАДАЧА: Определение расстояния от линии для каждого объекта (например, направление света и положение центра, затем проверка расстояния от этой линии).
                //
                // // Расчет ограничивающей сферы.
                // {
                //     // Перемещение/масштабирование границ.
                //     FVec3 ExtentsMin = g->extents.min * model;
                //     FVec3 ExtentsMax = g->extents.max * model;

                //     f32 min = MMIN(MMIN(ExtentsMin.x, ExtentsMin.y), ExtentsMin.z); 
                //     f32 max = MMAX(MMAX(ExtentsMax.x, ExtentsMax.y), ExtentsMax.z); 
                //     f32 diff = Math::abs(max - min);
                //     f32 radius = diff * 0.5F;

                //     // Перемещение/масштабирование центра.
                //     FVec3 center = g->center * model;

                //     if (frustum_intersects_sphere(&state->camera_frustum, &center, radius)) {
                //         // Добавьте его в список для отображения.
                //         GeometryRenderData data {
                //           .model = model,
                //           .geometry = g,
                //           .UniqueID = mesh.id.UniqueID,
                //         };

                //         darray_push(game_inst->frame_data.world_geometries,
                //         data);

                //         draw_count++;
                //     }
                // }

                // Расчет AABB
                {
                    // Перемещение/масштабирование границ.
                    // FVec3 ExtentsMin = g->extents.min * model;
                    FVec3 ExtentsMax = g->extents.max * model;

                    // Переместите/масштабируйте центр.
                    FVec3 center = g->center * model;
                    FVec3 HalfExtents = {
                        Math::abs(ExtentsMax.x - center.x),
                        Math::abs(ExtentsMax.y - center.y),
                        Math::abs(ExtentsMax.z - center.z),
                    };

                    if (f.IntersectsAABB(center, HalfExtents)) {
                        // Добавьте его в список для рендеринга.
                        GeometryRenderData data {
                            .model              = model,
                            .material           = g->material,
                            .UniqueID           = mesh.id.UniqueID,
                            .VertexCount        = g->VertexCount,
                            .VertexElementSize  = g->VertexElementSize,
                            .VertexBufferOffset = g->VertexBufferOffset,
                            .IndexCount         = g->IndexCount,
                            .IndexElementSize   = g->IndexElementSize,
                            .IndexBufferOffset  = g->IndexBufferOffset,
                            .WindingInverted    = WindingInverted
                        };

                        // Проверьте, прозрачен ли объект. Если да, поместите его в отдельный временный массив, 
                        // который будет отсортирован по расстоянию от камеры. В противном случае, 
                        // поместите данные непосредственно в массив OutGeometries.
                        bool HasTransparency = false;
                        if (g->material->type == Material::Type::PBR) {
                            // Проверьте диффузную карту (слот 0).
                            HasTransparency = ((g->material->maps[0].texture->flags & Texture::HasTransparency) != 0);
                        }

                        if (HasTransparency) {
                            // Для сеток с прозрачностью добавьте их в отдельный список, который будет отсортирован по расстоянию позже.
                            // Получите центр, извлеките глобальную позицию из матрицы модели и добавьте её к центру, 
                            // затем вычислите расстояние между ним и камерой и, наконец, сохраните результат в список для сортировки.
                            // ПРИМЕЧАНИЕ: Это не идеально подходит для полупрозрачных сеток, которые пересекаются, но для наших целей этого достаточно.
                            FVec3 GeometryCenter = VectorTransform(g->center, 1.F, model);
                            f32 distance = Distance(GeometryCenter, center);

                            TransparentGeometries.EmplaceBack(data, Math::abs(distance));
                        } else {
                            OutGeometries.PushBack(data);
                        }
                        rFrameData.DrawnMeshCount++;
                    }
                }
            }
        }
    }

    // Отсортируйте непрозрачные объекты по материалу.
    Moon::QuickSort(sizeof(GeometryRenderData), OutGeometries.data, 0, OutGeometries.Length() - 1, GeometryRenderDataCompare);

    // Отсортируйте прозрачные объекты, затем добавьте их в массив OutGeometries.
    u32 TransparentGeometryCount = TransparentGeometries.Length();
    Moon::QuickSort(sizeof(GeometryDistance), TransparentGeometries.Data(), 0, TransparentGeometryCount - 1, GeometryDistanceCompare);
    for (u32 i = 0; i < TransparentGeometryCount; ++i) {
        OutGeometries.PushBack(TransparentGeometries[i].g);
    }

    return true;
}

bool Scene::MeshRenderDataQueryFromLine(FVec3 direction, FVec3 center, f32 radius, FrameData &rFrameData, DArray<GeometryRenderData> &OutGeometries)
{
    DArray<GeometryDistance> TransparentGeometries{ AllocatorType::Temp };
    OutGeometries = DArray<GeometryRenderData>(rFrameData.FrameAllocator);

    u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; ++i) {
        Mesh& mesh = meshes[i];
        if (mesh.generation != INVALID::U8ID) {
            Matrix4D model = mesh.transform.GetWorld();
            bool WindingInverted = mesh.transform.determinant < 0;

            for (u32 j = 0; j < mesh.GeometryCount; ++j) {
                Geometry* geometry = mesh.geometries[j];

                // ЗАДАЧА: сохранить это где-нибудь...
                //
                // Перевести/масштабировать границы.
                FVec3 ExtentsMin = geometry->extents.min * model;
                FVec3 ExtentsMax = geometry->extents.max * model;
                // Переместите/масштабируйте центр.
                FVec3 TransformedCenter = geometry->center * model;
                // Найдите объект, наиболее удаленный от центра.
                f32 MeshRadius = MMAX(Distance(ExtentsMin, TransformedCenter), Distance(ExtentsMax, TransformedCenter));

                f32 DistToLine = DistanceToLine(TransformedCenter, center, direction);

                // Находится на расстоянии, поэтому включите его.
                if ((DistToLine - MeshRadius) <= radius) {
                    // Добавьте его в список для отображения.
                    GeometryRenderData data {
                        .model              = model,
                        .material           = geometry->material,
                        .UniqueID           = mesh.id.UniqueID,
                        .VertexCount        = geometry->VertexCount,
                        .VertexElementSize  = geometry->VertexElementSize,
                        .VertexBufferOffset = geometry->VertexBufferOffset,
                        .IndexCount         = geometry->IndexCount,
                        .IndexElementSize   = geometry->IndexElementSize,
                        .IndexBufferOffset  = geometry->IndexBufferOffset,
                        .WindingInverted = WindingInverted
                    };

                    // Проверьте, прозрачен ли объект. Если да, поместите его в отдельный временный массив, 
                    // который будет отсортирован по расстоянию от камеры. В противном случае, 
                    // поместите его непосредственно в массив ext_data->geometries.
                    bool HasTransparency = false;
                    if (geometry->material->type == Material::Type::PBR) {
                        // Проверьте диффузную карту (слот 0).
                        HasTransparency = ((geometry->material->maps[0].texture->flags & Texture::HasTransparency) != 0);
                    }

                    if (HasTransparency) {
                        // Для сеток с прозрачностью добавьте их в отдельный список, который будет отсортирован по расстоянию позже.
                        // Получите центр, извлеките глобальную позицию из матрицы модели и добавьте её к центру, затем вычислите расстояние между ним и камерой и, наконец, сохраните результат в список для сортировки.
                        // ПРИМЕЧАНИЕ: Это не идеально подходит для полупрозрачных сеток, которые пересекаются, но для наших целей этого достаточно.
                        FVec3 GeometryCenter = VectorTransform(geometry->center, 1.F, model);
                        f32 distance = Distance(GeometryCenter, center);

                        TransparentGeometries.EmplaceBack(data, Math::abs(distance));
                    } else {
                        OutGeometries.PushBack(data);
                    }
                    rFrameData.DrawnMeshCount++;
                }
            }
        }
    }

    // Отсортируйте непрозрачные объекты по материалу.
    Moon::QuickSort(sizeof(GeometryRenderData), OutGeometries.data, 0, OutGeometries.Length() - 1, GeometryRenderDataCompare);

    // Отсортируйте прозрачные объекты, затем добавьте их в массив ext_data->geometries.
    u32 TransparentGeometryCount = TransparentGeometries.Length();
    Moon::QuickSort(sizeof(GeometryDistance), TransparentGeometries.Data(), 0, TransparentGeometryCount - 1, GeometryDistanceCompare);
    for (u32 i = 0; i < TransparentGeometryCount; ++i) {
        OutGeometries.PushBack(TransparentGeometries[i].g);
    }

    return true;
}

bool Scene::TerrainRenderDataQuery(const Frustum &f, FVec3 center, FrameData &rFrameData, DArray<GeometryRenderData> &OutTerrainGeometries)
{
    OutTerrainGeometries = DArray<GeometryRenderData>(rFrameData.FrameAllocator);
    u32 TerrainCount = terrains.Length();
    for (u32 i = 0; i < TerrainCount; ++i) {
        Terrain& terrain = terrains[i];
        Matrix4D model = terrain.xform.GetWorld();
        bool WindingInverted = terrain.xform.determinant < 0;

        // Проверьте каждый фрагмент, чтобы убедиться, что он находится в поле зрения.
        for (u32 c = 0; c < terrain.ChunkCount; c++) {
            Terrain::Chunk& chunk = terrain.chunks[c];

            if (chunk.generation != INVALID::U16ID) {
                // Расчет AABB
                FVec3 gCenter, HalfExtents;

                // ЗАДАЧА: сохранить это где-нибудь...
                //
                // Переместить/масштабировать границы.
                // FVec3 ExtentsMin = g->extents.min * model;
                FVec3 ExtentsMax = chunk.extents.max * model;

                // Переместить/масштабировать центр.
                gCenter = chunk.center * model;
                HalfExtents = FVec3(
                    Math::abs(ExtentsMax.x - gCenter.x),
                    Math::abs(ExtentsMax.y - gCenter.y),
                    Math::abs(ExtentsMax.z - gCenter.z)
                );

                // ЗАДАЧА: переделать
                if (f.IntersectsAABB(gCenter, HalfExtents)) {
                    GeometryRenderData* grd = OutTerrainGeometries.PushBack();
                    grd->model = model;
                    grd->material = chunk.material;
                    grd->UniqueID = terrain.id.UniqueID;
                    grd->VertexCount = chunk.TotalVertexCount;
                    grd->VertexElementSize = sizeof(TerrainVertex);
                    grd->VertexBufferOffset = chunk.VertexBufferOffset;
                    // Использовать индексы для текущего уровня детализации.
                    grd->IndexCount = chunk.lods[chunk.CurrentLOD].TotalIndexCount;
                    grd->IndexElementSize = sizeof(u32);
                    grd->IndexBufferOffset = chunk.lods[chunk.CurrentLOD].IndexBufferOffset;
                    grd->WindingInverted = WindingInverted;
                }
            }
        }
    }

    return true;
}

bool Scene::TerrainRenderDataQueryFromLine(FVec3 direction, FVec3 center, f32 radius, FrameData &rFrameData, DArray<GeometryRenderData> &OutTerrainGeometries)
{
    OutTerrainGeometries = DArray<GeometryRenderData>(rFrameData.FrameAllocator);
    u32 TerrainCount = terrains.Length();
    for (u32 i = 0; i < TerrainCount; ++i) {
        Terrain& terrain = terrains[i];
        Matrix4D model = terrain.xform.GetWorld();
        bool WindingInverted = terrain.xform.determinant < 0;

        // Проверьте каждый фрагмент, чтобы узнать, находится ли он в поле зрения.
        for (u32 c = 0; c < terrain.ChunkCount; ++c) {
            Terrain::Chunk& chunk = terrain.chunks[c];

            if (chunk.generation != INVALID::U16ID) {
                // ЗАДАЧА: где-нибудь это закэшировать...
                //
                // Выполнить перенос/масштабирование границ.
                FVec3 ExtentsMin = chunk.extents.min * model;
                FVec3 ExtentsMax = chunk.extents.max * model;
                // Выполнить перенос/масштабирование центра.
                FVec3 TransformedCenter = chunk.center * model;
                // Найти точку, наиболее удаленную от центра.
                f32 MeshRadius = MMAX(Distance(ExtentsMin, TransformedCenter), Distance(ExtentsMax, TransformedCenter));

                f32 DistToLine = DistanceToLine(TransformedCenter, center, direction);

                // Находится на расстоянии, поэтому включите его
                if ((DistToLine - MeshRadius) <= radius) {
                    // Добавьте его в список для рендеринга.
                    GeometryRenderData* grd = OutTerrainGeometries.PushBack();
                    grd->model = model;
                    grd->material = chunk.material;
                    grd->VertexCount = chunk.TotalVertexCount;
                    grd->VertexBufferOffset = chunk.VertexBufferOffset;

                    // Используйте индексы для текущего уровня детализации.
                    grd->IndexCount = chunk.lods[chunk.CurrentLOD].TotalIndexCount;
                    grd->IndexBufferOffset = chunk.lods[chunk.CurrentLOD].IndexBufferOffset;
                    grd->IndexElementSize = sizeof(u32);
                    grd->UniqueID = terrain.id.UniqueID;
                    grd->WindingInverted = WindingInverted;
                }
            }
        }
    }

    return true;
}

void Scene::ActualUnload()
{
    if (skyboxes) {
        if (!skyboxes->Unload()) {
            MERROR("Не удалось выгрузить скайбокс");
        }
        skyboxes->Destroy();
        skyboxes = nullptr;
    }

    const u32 MeshCount = meshes.Length();
    for (u32 i = 0; i < MeshCount; ++i) {
        if (meshes[i].generation != INVALID::U8ID) {
            // Выгрузите все отладочные данные.
            if (meshes[i].DebugData) {
                auto debug = (SceneDebugData*)meshes[i].DebugData;

                debug->box.Unload();
                debug->box.Destroy();

                MemorySystem::Free(meshes[i].DebugData, sizeof(SceneDebugData), Memory::Resource);
                meshes[i].DebugData = nullptr;
            }

            // Выгрузите саму сетку
            if (!meshes[i].Unload()) {
                MERROR("Не удалось выгрузить сетку.");
            }
            meshes[i].Destroy();
        }
    }

    const u32 TerrainCount = terrains.Length();
    for (u32 i = 0; i < TerrainCount; ++i) {
        if (!terrains[i].Unload()) {
            MERROR("Не удалось выгрузить местность.");
        }
        terrains[i].Destroy();
    }

    // Отладочная сетка.
    grid.Unload() ? grid.Destroy() : MWARN("Не удалось выгрузить отладочную сетку.");

    if (DirLight) {
        if (!RemoveDirectionalLight()) {
            MERROR("Не удалось выгрузить/удалить направленный свет.");
        }

        if (DirLight && DirLight->DebugData) {
            auto debug = reinterpret_cast<SceneDebugData*>(DirLight->DebugData);
            // Выгрузить данные о направленной световой линии.
            debug->line.Unload();
            debug->line.Destroy();
            MemorySystem::Free(DirLight->DebugData, sizeof(SceneDebugData), Memory::Resource);
            DirLight->DebugData = nullptr;
        }
    }
    

    auto lightSys = (LightSystem*)SystemsManager::GetState(SystemsManager::Light);
    const u32 pLightCount = PointLights.Length();
    for (u32 i = 0; i < pLightCount; ++i) {
        // ЗАДАЧА: Если есть ресурс для выгрузки, это должно быть сделано до следующей строки. Пример: поле, представляющее позицию/цвет
        if (!lightSys->RemovePoint(&PointLights[i])) {
            MWARN("Не удалось выгрузить/удалить точечный свет.");
        }

        // Уничтожьте отладочные данные, если они существуют.
        if (PointLights[i].DebugData) {
            auto debug = reinterpret_cast<SceneDebugData*>(PointLights[i].DebugData);
            debug->box.Unload();
            debug->box.Destroy();
            MemorySystem::Free(PointLights[i].DebugData, sizeof(SceneDebugData), Memory::Resource);
            PointLights[i].DebugData = nullptr;
        }
    }

    // Обновите состояние, чтобы показать, что сцена инициализирована.
    state = State::Unloaded;

    // Также уничтожьте сцену.
    DirLight = nullptr;
    skyboxes = nullptr;

    if (pLightCount > 0) {
        PointLights.Destroy();
    }

    if (MeshCount > 0) {
        meshes.Destroy();
    }

    if (terrains) {
        terrains.Destroy();
    }

    // MemorySystem::ZeroMem(this, sizeof(SimpleScene));
}
