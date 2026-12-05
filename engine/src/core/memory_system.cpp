#include "memory_system.h"

#include "platform/platform.hpp"
#include "core/engine.h"

#include <cstring>
#include <stdio.h>
#include <new>

static const char* MemoryTagStrings[Memory::MaxTags] = {
    "ARRAY      ",
    "BST        ",
    "BITMAP_FONT",
    "DARRAY     ",
    "DICT       ",
    "DIRECT3D   ",
    "ENGINE     ",
    "ENTITY     ",
    "ENTITY NODE",
    "GPU_LOCAL  ",
    "GAME       ",
    "HASHTABLE  ",
    "JOB        ",
    "KEYMAP     ",
    "LINEAR ALLC",
    "MAP        ",
    "MAT INST   ",
    "OPENGL     ",
    "RENDERER   ",
    "RESOURCE   ",
    "RING QUEUE ",
    "SCENE      ",
    "STACK      ",
    "STRING     ",
    "SYSTEM_FONT",
    "TRANSFORM  ",
    "TEXTURE    ",
    "UI         ",
    "VULKAN     ",
    "VULKAN_EXT ",
    "UNKNOWN    "
};

MemorySystem::MemorySystem(u64 TotalAllocSize, u64 AllocatorMemoryRequirement, void* AllocatorBlock) 
: 
TotalAllocSize(TotalAllocSize), 
TotalAllocated(), 
TaggedAllocations(), 
AllocCount(), 
AllocatorMemoryRequirement(AllocatorMemoryRequirement), 
allocator(), 
AllocatorBlock(AllocatorBlock), 
AllocationMutex(),
FreeSpace(),
BufferSize(MEGABYTES(100)),
EndBuffer(),
CurrentIndex()
{}

MemorySystem::~MemorySystem()
{
    // state->allocator.Destroy();
}

bool MemorySystem::Initialize(u64 TotalAllocSize)
{
    // Сумма, необходимая состоянию системы.
    u64 StateMemoryRequirement = sizeof(MemorySystem);

    // Выясните, сколько места нужно динамическому распределителю.
    u64 AllocRequirement = 0;
    DynamicAllocator::MemoryRequirement(TotalAllocSize, AllocRequirement);

    // Вызовите распределитель платформы, чтобы получить память для всей системы, включая состояние.
    // ЗАДАЧА: выравнивание памяти
    u8* block = new u8[StateMemoryRequirement + AllocRequirement]();
    if (!block) {
        MFATAL("Не удалось выделить память в системе, и система не может продолжить работу.");
        return false;
    }

    // Состояние находится в первой части массивного блока памяти.
    state = new(block) MemorySystem(
        TotalAllocSize, 
        AllocRequirement, 
        block + StateMemoryRequirement // Блок распределителя находится в том же блоке памяти, но после состояния.
    );

    if (!state->allocator.Create(TotalAllocSize, state->AllocatorBlock)) {
        MFATAL("Система памяти не может настроить внутренний распределитель. Работа приложения не может быть продолжена.");
        return false;
    }

    // Создание мьютекса распредлителя
    if (!state->AllocationMutex) {
        MFATAL("Невозможно создать мьютекс выделения!");
        return false;
    }

    state->FreeSpace = TotalAllocSize; // 1024 гибибайта
    state->EndBuffer = state->FreeSpace - MEGABYTES(100);
    state->CurrentIndex = TotalAllocSize - 1;

    MDEBUG("Система памяти успешно выделила %llu байт.", TotalAllocSize);
    return true;
}

MINLINE void MemorySystem::Shutdown()
{
    if (state) {
        //state->allocator.Destroy();
        // Освободите целый блок.
        //platform_free(state_ptr, state_ptr->allocator_memory_requirement + sizeof(memory_system_state));
        u8* block = (u8*)state;
        state = nullptr;
        delete[] block;
    }
}

void *MemorySystem::AllocateAligned(u64 bytes, u16 alignment, Memory::Tag tag, bool nullify, bool def)
{
    if (tag == Memory::Unknown) {
        MWARN("MMemory::AllocateAligned вызывается с использованием MemoryTag::Unknown. Переклассифицировать это распределение.");
    }

    // Либо выделяйте из системного распределителя, либо из ОС. Последнее никогда не должно произойти.
    u8* block = nullptr;

    if (state && !def) {
        // Убедитесь, что многопоточные запросы не мешают друг другу.
        if (!state->AllocationMutex.Lock()) {
            MFATAL("Ошибка получения блокировки мьютекса во время выделения.");
            return nullptr;
        }

        if (alignment > 1) {
            block = (u8*)state->allocator.AllocateAligned(bytes, alignment);
        } else {
            block = (u8*)state->allocator.Allocate(bytes);
        }
        
        state->AllocationMutex.Unlock();
    } else {
        if (!state) {
            // Если система еще не запустилась, предупредите об этом, но дайте пока память.
            MWARN("Memory::AllocateAligned вызывается перед инициализацией системы памяти.");
        }
        // ЗАДАЧА: Memory alignment
        block = new u8[bytes];
    }

    
    if (block) {
        state->FreeSpace -= bytes;
        state->TotalAllocated += bytes;
        state->TaggedAllocations[tag] += bytes;
        state->new_tagged_allocations[tag] += bytes;
        state->AllocCount++;
        if (nullify) {
            MemorySystem::ZeroMem(block, alignment > 1 ? bytes - alignment - 5 : bytes);
        }
        return block;
    }
    
    MFATAL("MMemory::AllocateAligned не удалось успешно распределить.");
    return nullptr;
}

void *MemorySystem::AllocateTemp(u64 bytes, bool nullify)
{
    if (state->BufferSize < bytes) {
        MERROR("Во временном буфере не достаточно памяти!");
        return nullptr;
    }

    if (!state->AllocationMutex.Lock()) {
        MFATAL("Ошибка получения блокировки мьютекса во время выделения.");
        return nullptr;
    }
    
    if (state->FreeSpace < state->BufferSize) {
        state->BufferSize /= 2;
        state->EndBuffer += state->BufferSize;
    }

    state->CurrentIndex -= bytes;

    if (state->CurrentIndex < state->EndBuffer ) {
        state->CurrentIndex = state->TotalAllocSize - 1 - bytes;
    }

    void* block = (u8*)state->AllocatorBlock + state->CurrentIndex;

    state->AllocationMutex.Unlock();
    
    return nullify ? ZeroMem(block, bytes) : block;
}

void *MemorySystem::Realloc(void *ptr, u64 size, u64 NewSize, Memory::Tag tag, bool copy)
{
    if (NewSize == size) {
        return ptr;
    }
    
    if (tag == Memory::Unknown) {
        MWARN("MMemory::AllocateAligned вызывается с использованием MemoryTag::Unknown. Переклассифицировать это распределение.");
    }

    // Либо выделяйте из системного распределителя, либо из ОС. Последнее никогда не должно произойти.
    u8* block = nullptr;
    u64 DeltaSize = 0;
    if (NewSize > size) {
        DeltaSize = NewSize - size;
    } else {
        auto p = (u8*)ptr + NewSize;
        u64 u = size - NewSize;
        MTRACE("Освобождается облась памяти %p развером %u", p, u);
        Free(p, u, tag);
        return ptr;
    }

    if (state) {
        // Убедитесь, что многопоточные запросы не мешают друг другу.
        if (!state->AllocationMutex.Lock()) {
            MFATAL("Ошибка получения блокировки мьютекса во время выделения.");
            return nullptr;
        }

        if (ptr) {
            block = (u8*)state->allocator.Realloc(ptr, size, NewSize);

            if (ptr != block && copy) {
                CopyMem(block, ptr, size);
            }
        } else {
            block = (u8*)state->allocator.Allocate(NewSize);
        }
        MTRACE("Присваивается новый указатель: %p старому: %p с размером %u", block, ptr, size);
        state->AllocationMutex.Unlock();
    }

    if (block) {
        state->FreeSpace -= DeltaSize;
        state->TotalAllocated += DeltaSize;
        state->TaggedAllocations[tag] += DeltaSize;
        return block;
    }
    
    MFATAL("MMemory::Realloc не удалось успешно распределить.");
    return nullptr;
}

void MemorySystem::AllocateReport(u64 size, Memory::Tag tag)
{
    // Убедитесь, что многопоточные запросы не подавляют друг друга.
    if (!state->AllocationMutex.Lock()) {
        MFATAL("Ошибка получения блокировки мьютекса во время отчета о распределении.");
        return;
    }
    state->TotalAllocated += size;
    state->TaggedAllocations[tag] += size;
    state->new_tagged_allocations[tag] += size;
    state->AllocCount++;
    state->AllocationMutex.Unlock();
}

void MemorySystem::FreeAligned(void *block, u64 size, u16 alignment, Memory::Tag tag, bool def)
{
    if (block) {
        if (tag == Memory::Unknown) {
            MWARN("free вызывается с использованием MemoryTag::Unknown. Переклассифицировать это распределение.");
        }
        if (state && !def) {
            if (!state->AllocationMutex.Lock()) {
                MFATAL("Невозможно получить блокировку мьютекса для операции освобождения. Вероятно повреждение кучи.");
                return;
            }
            state->FreeSpace += size;
            state->TotalAllocated -= size;
            state->TaggedAllocations[tag] -= size;
            state->new_tagged_allocations[tag] -= size;
            state->AllocCount--;
            // bool result = 
            state->allocator.Free(block, size, alignment);
            // Если освобождение не удалось, возможно, это связано с тем, что выделение было выполнено до запуска этой системы. 
            // Поскольку это абсолютно должно быть исключением из правил, попробуйте освободить его на уровне платформы. 
            // Если это не удастся, значит, начнется какой-то другой вид мошенничества, и у нас возникнут более серьезные проблемы.
            /*if (!result) {
                // ЗАДАЧА: Выравнивание памяти
                u8* ptrRawMem = reinterpret_cast<u8*>(block);
                delete[] ptrRawMem;
            }*/
            state->AllocationMutex.Unlock();
        } else {
            u8* ptrRawMem = (u8*)block;
            delete[] ptrRawMem;
        }
    }
}

void MemorySystem::FreeReport(u64 size, Memory::Tag tag)
{
    // Убедитесь, что многопоточные запросы не подавляют друг друга.
    if (!state->AllocationMutex.Lock()) {
        MFATAL("Ошибка получения блокировки мьютекса во время отчета о распределении.");
        return;
    }
    state->TotalAllocated -= size;
    state->TaggedAllocations[tag] -= size;
    state->new_tagged_allocations[tag] -= size;
    state->AllocCount--;
    state->AllocationMutex.Unlock();
}

MemorySystem *MemorySystem::GetInstance()
{
    return state;
}

constexpr void *MemorySystem::ZeroMem(void *block, u64 bytes)
{
    return memset(block, 0, bytes);
}

void* MemorySystem::CopyMem(void *dest, const void *source, u64 bytes)
{
    return std::memmove(dest, source, bytes);
}

bool MemorySystem::Compare(const void *buf1, const void *buf2, u64 size)
{
    return std::memcmp(buf1, buf2, size) == 0;
}

void *MemorySystem::SetMemory(void *dest, i32 value, u64 bytes)
{
    return std::memset(dest, value, bytes);
}

u64 MemorySystem::GetMemoryAllocCount()
{
    return state->AllocCount;
}

template <class U, class... Args>
inline void MemorySystem::Construct(U *ptr, Args &&...args)
{
    //new(start) U(std::forward<Args>(args)...);
}

MString MemorySystem::GetMemoryUsageStr()
{
    char buffer[8000] = "Использование системной памяти (с тегами):\n";
    u64 offset = MString::Length(buffer);
    for (u32 i = 0; i < Memory::MaxTags; ++i) {
        f32 amounts[3] = {1.F, 1.F, 1.F};
        const char* unit[3] = { GetUnitForSize(state->TaggedAllocations[i], amounts[0]),
        GetUnitForSize(state->new_tagged_allocations[i], amounts[1]),
        GetUnitForSize(state->new_tagged_deallocations[i], amounts[2]) };

        i32 length = snprintf(buffer + offset, 8000, "  %s: %-7.2f %-3s [+ %-7.2f %-3s | - %-7.2f%-3s]\n", MemoryTagStrings[i],
             amounts[0], unit[0], amounts[0], unit[1], amounts[2], unit[2]);
        offset += length;
    }
    MemorySystem::ZeroMem(&state->new_tagged_allocations, sizeof(state->new_tagged_allocations));
    MemorySystem::ZeroMem(&state->new_tagged_deallocations, sizeof(state->new_tagged_deallocations));
    {
        // Рассчет общего использования памяти
        u64 TotalSpace = state->allocator.TotalSpace();
        u64 FreeSpace = state->allocator.FreeSpace();
        u64 UsedSpace = TotalSpace - FreeSpace;

        f32 UsedAmount = 1.F;
        const char* UsedUnit = GetUnitForSize(UsedSpace, UsedAmount);

        f32 TotalAmount = 1.F;
        const char* TotalUnit = GetUnitForSize(TotalSpace, TotalAmount);

        f64 PercentUsed = (f64)(UsedSpace) / TotalSpace;

        i32 length = snprintf(buffer + offset, 8000, " Общее использование памяти: %.2f%s of %.2f%s (%.2f%%)\n", UsedAmount, UsedUnit, TotalAmount, TotalUnit, PercentUsed);
        offset += length;
    }
    
    return buffer;
}

const char* MemorySystem::GetUnitForSize(u64 SizeBytes, f32 &OutAmount)
{
    if (SizeBytes >= GIBIBYTES(1)) {
        OutAmount = (f64)SizeBytes / GIBIBYTES(1);
        return "GiB";
    } else if (SizeBytes >= MEBIBYTES(1)) {
        OutAmount = (f64)SizeBytes / MEBIBYTES(1);
        return "MiB";
    } else if (SizeBytes >= KIBIBYTES(1)) {
        OutAmount = (f64)SizeBytes / KIBIBYTES(1);
        return "KiB";
    } else {
        OutAmount = (f32)SizeBytes;
        return "B";
    }
}

/*void * MMemory::operator new(u64 size)
{
    return LinearAllocator::Instance().Allocate(size);
}*/
