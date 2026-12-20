#pragma once

#include "core/identifier.h"
#include "core/handle.h"

struct MAPI DebugLine3D {
    Identifier id;
    MString name;
    FVec3 Point0;
    FVec3 Point1;
    FVec4 colour;
    Handle xform;
    Handle XformParent;
    bool IsDirty;
    
    u32 VertexCount;
    struct ColourVertex3D *vertices;

    Geometry geometry;

    constexpr DebugLine3D() = default;
    DebugLine3D(const FVec3& Point0, const FVec3& Point1, Handle parent = Handle());
    // ~DebugLine3D();

    operator bool() {
        if (id == INVALID::ID) {
            return false;
        }
        return true;
    }

    bool Create(const FVec3& Point0, const FVec3& Point1, Handle parent = Handle());
    void Destroy();
    void SetParent(Handle parent) { XformParent = parent; }
    void SetColour(const FVec4& colour);
    void SetPoints(const FVec3& Point0, const FVec3& Point1);
    bool Initialize();
    bool Load();
    void RenderFramePrepare(const struct FrameData& rFrameData);
    bool Unload();
    bool Update() { return true; }

    // void* operator new(u64 size);
    // void operator delete(void* ptr, u64 size);

private:
    void UpdateVertColour();
    void RecalculatePoints();
};
