#include "resource_structs.h"
#include "core/memory_system.h"

void *ImageResourceData::operator new(u64 size) {
    return MemorySystem::Allocate(size, Memory::Texture);
}

void ImageResourceData::operator delete(void *ptr, u64 size) {
    MemorySystem::Free(ptr, size, Memory::Texture);
}

void *TextureMap::operator new(u64 size) {
    return MemorySystem::Allocate(size, Memory::Renderer);
}

void TextureMap::operator delete(void *ptr, u64 size) {
    MemorySystem::Free(ptr, size, Memory::Renderer);
}

void *Geometry::operator new[](u64 size) {
    return MemorySystem::Allocate(size, Memory::Array);
}

void Geometry::operator delete[](void *ptr, u64 size) {
    MemorySystem::Free(ptr, size, Memory::Array);
}

void *Material::operator new(u64 size) {
    return MemorySystem::Allocate(size, Memory::MaterialInstance);
}

void Material::operator delete(void *ptr, u64 size) {
    MemorySystem::Free(ptr, size, Memory::MaterialInstance);
}

void *SceneConfig::operator new(u64 size) {
    return MemorySystem::Allocate(size, Memory::Scene);
}

void SceneConfig::operator delete(void *ptr, u64 size) {
    MemorySystem::Free(ptr, size, Memory::Scene);
}
