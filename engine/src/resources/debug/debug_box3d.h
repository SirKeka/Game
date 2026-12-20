#pragma once

#include "core/handle.h"
#include "math/vertex.h"
#include "core/identifier.h"

struct MAPI DebugBox3D {
    Identifier id;
    MString name;
    FVec3 size;
    FVec4 colour;
    Handle xform;
    Handle ParentXform;
    bool IsDirty;

    u32 VertexCount;
    ColourVertex3D* vertices;

    Geometry geometry;

    constexpr DebugBox3D() = default;
    DebugBox3D(FVec3 size, Handle parent = Handle())
    : id(), name(), size(size),
    colour(FVec4::One()), // Белый цвет по умолчанию
    xform(), ParentXform(parent), IsDirty(true), VertexCount(), vertices(nullptr), geometry() {}
    // ~DebugBox3D();
    void Destroy() { id = INVALID::ID; }

    explicit operator bool() const { return id != INVALID::ID; }

    void SetColour(const FVec4& colour);
    void SetExtents(const Extents3D& extents);
    void SetParent(Handle parent) { ParentXform = parent; }
    void SetPoints(FVec4* points);
    void RenderFramePrepare(const struct FrameData& rFrameData);

    bool Initialize();
    bool Load();
    bool Unload();

    bool Update() { return true; }
private:
    void RecalculateExtents(const Extents3D& extents);
    void UpdateVertColour();
};