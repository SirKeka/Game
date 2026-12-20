#pragma once

#include "resource_structs.h"
#include "core/identifier.h"
#include "math/extents.h"

struct MeshConfig {
    MString ResourceName;
    u16 GeometryCount;
    GeometryConfig* gConfigs;
};


struct MAPI Mesh {
    MString name{         };
    MString ResourceName{ };

    Identifier id{INVALID::ID};
    u8 generation{INVALID::U8ID};
    ResourceState state{  };
    u16 GeometryCount{    };
    // struct GeometryConfig* gconfigs; // ЗАДАЧА: нужно ли это вообще хранить?
    struct Geometry** geometries{};
    Extents3D extents{    };
    void* DebugData{      };

    struct PacketData {
        u32 MeshCount;
        Mesh** meshes;
    };

    // bool Load(const char* ResourceName);
    bool Create(struct MeshConfig& config);
    bool Initialize();
    bool Load();
    bool Unload();
    bool Destroy();
};
