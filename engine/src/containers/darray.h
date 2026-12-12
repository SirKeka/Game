#pragma once

#include "core/memory_system.h"
#include "memory/linear_allocator.h"

#include <utility>

enum class AllocatorType : u8 {
    Standart, Temp, Frame
};

template<typename T>
class MAPI DArray
{
// Функции
public:
    constexpr DArray(AllocatorType type = AllocatorType::Standart) : data((T*)Alloc(sizeof(Header) + sizeof(T), type)) { }
    constexpr explicit DArray(u32 capacity, AllocatorType type = AllocatorType::Standart, LinearAllocator* allocator = nullptr) : data((T*)Alloc(sizeof(Header) + (sizeof(T) * capacity), type, allocator)) { }
    constexpr explicit DArray(LinearAllocator* allocator) : data() {}

    /// @brief Создает массив с заданным числом элементов, заполненный одним определенным значением
    /// @param count количество элементов
    /// @param value значение, которым должны заполнится все элементы
    constexpr explicit DArray(u32 count, const T& value) : data((T*)Alloc(sizeof(Header) + sizeof(T))) {
        for (u32& size = GetHeader()->size; size < count; size++) { data[size] = value; }
    }

    /// @brief Конструктор копирования
    /// @param other динамический массив из которого нужно копировать данные
    constexpr DArray(const DArray& other) : data() {
        if (!other.data) { return; }

        Header* other_header = other.GetHeader();

        data = (T*)Alloc(sizeof(Header) + (sizeof(T) * other_header->size), other_header->type, other_header->allocator);

        u32& size = GetHeader()->size;
        for (; size < other_header->size; size++) { data[size] = other.data[size]; }
    }
    /// @brief Конструктор перемещения
    /// @param other динамический массив из которого нужно переместить данные
    constexpr DArray(DArray&& other) : data(other.data) { other.data = nullptr; }

    ~DArray() { Destroy(); }

    // Операторы--------------------------------------------------------------------------------

    /// @brief Присваивает внутренние данные одного массива другому.
    /// ПРИМЕЧАНИЕ: если будет удалены данные одного массива то и второго тоже
    /// @param darr константная ссылка на массив данные которого нужно присвоить
    /// @return Возвращает ссылку на динамический массив
    DArray& operator=(const DArray& da) {
        if (!da) { return *this; }
        
        Header* header = nullptr;
        Header* da_header = da.GetHeader();
        if (data) {
            header = GetHeader();
            if (header->size > 0) { Clear(); }
            Resize(da_header->size);
        } else {
            data = (T*)Alloc(sizeof(Header) + (da_header->size * sizeof(T)), da_header->type, da_header->allocator);
            header = GetHeader();
        }

        for (u64 i = 0; i < da_header->size; i++) { data[i] = da.data[i]; }
        header->size = da_header->size;
        header->allocator = da_header->allocator;
        
        return *this;
    }

    DArray& operator=(DArray&& darr) {
        if (data) { Destroy(); }
        data = darr.data;
        darr.data = nullptr;
        return *this;
    }

    explicit operator bool() const {
        return data;
    }

    // Доступ к элементу------------------------------------------------------------------------

    constexpr T& operator [] (u32 index) { return data[index]; }
    constexpr const T& operator [] (u32 index) const { return data[index]; }

    // void Create(T* data, u32 size, AllocatorType type = AllocatorType::Standart) {
    //     if (this->data) {
    //         MERROR("Динамический массив уже был создан!");
    //         return;
    //     }
    //     
    //     this->data = data;
    //     this->size = capacity = size;
    //     this->type = type;
    // }

    /// @brief Находит самый левый узел в дереве (минимальный ключ) и возвращает итератор на него.
    T* begin() { return data; }

    const T* begin() const { return data; }

    T* end() { return data ? data + Length() : nullptr; }

    const T* end() const { return data ? data + Length() : nullptr; }

    // ------------------------------------------------------------------------Доступ к элементу

    /// @brief Возвращает указатель на базовый массив, служащий хранилищем элементов.
    /// @return Указатель на базовый массив, служащий хранилищем элементов.
    MINLINE T* Data() { return data; }

    /// @brief Возвращает указатель на базовый массив, служащий хранилищем элементов.
    /// @return Указатель на базовый массив.
    constexpr T* Data() const { return data; }

    // Емкость----------------------------------------------------------------------------------

    /// @brief Увеличивает емкость массива (общее количество элементов, 
    /// которые вектор может содержать без необходимости перераспределения) до значения, 
    /// большего или равного NewCap. Если значение NewCap больше текущей capacity(емкости), 
    /// выделяется новое хранилище, в противном случае функция ничего не делает.
    /// @param NewCap величина памяти которой нужно зарезервировать. 
    /// ПРИМЕЧАНИЕ: если ничего не указано или указан 0, то резервируется 2 при capacity = 2 или х2 при capacity > 0
    void Reserve(u32 NewCap = 0) {
        if (!data) { return; }
        
        Header* header = GetHeader();
        u32& capacity = header->capacity;
        if (capacity == NewCap) { return; }

        u64 CurrentSize = capacity * sizeof(T);
        
        capacity = NewCap ? NewCap : capacity * 2;

        u64 NewSize = capacity * sizeof(T); 
        T* NewData = nullptr;
        using enum AllocatorType;
        if (header->type == Frame) {
            if (CurrentSize == 0) { data = (T*)header->allocator->Allocate(NewSize); } 
            else { header->allocator->Allocate(NewSize - CurrentSize); }
        } else {
            NewData = (T*)Alloc(NewSize + sizeof(Header), header->type);
        }

        if (!NewData) {
            // size = capacity = 0;
            MERROR("DArray::Reserve: Не удалось выделить память");
            return;
        }
        MemorySystem::CopyMem(NewData, data, CurrentSize);
        data = NewData;
    }

    /// @brief Уменьшает емкость(capacity) массива до размера(size)
    void ShrinkToFit() {
        u32 size = Length();
        u32 capacity = Capacity();
        if (capacity > size && GetHeader()->type == AllocatorType::Standart) {
            MemorySystem::Free(data + size, (capacity - size) * sizeof(T), Memory::DArray);
            capacity = size;
        }
    }

    /// @return количество зарезервированных ячеек памяти типа Т
    constexpr u32 Capacity() const { return data ? GetHeader()->capacity : 0; }

    /// @return количество элементов контейнера
    constexpr u32 Length() const { return data ? GetHeader()->size : 0; }

    //-----------------------------------------------------------------------------------Емкость
    // Модифицирующие методы--------------------------------------------------------------------

    void Destroy() {
        if (!data) { return; }
        
        Clear();

        Header* header = GetHeader();
        switch (header->type) {
        case AllocatorType::Temp: case AllocatorType::Frame:
            break;
        
        default:
            MemorySystem::Free(header, (sizeof(T) * header->capacity) + sizeof(Header), Memory::DArray);
            break;
        }
        
        data = nullptr;
    }

    /// @brief Очищает массив. Емкость остается прежней.
    void Clear() {
        Header* header = GetHeader();
        if (data && header->size){
            for (u32 i = 0; i < header->size; i++) {
                data[i].~T();
            }
            
            header->size = 0;
        }
    }
 
    /// @return Возвращает ссылку на новый элемент в конце списка, для его последующего заполнения
    T& Acquire() {
        Header* header = GetHeader();
        if(header->size == header->capacity) { Reserve(); }

        T& ref = data[header->size];
        header->size++;

        return ref;
    }

    /// @brief Добавляет заданное значение элемента в конец контейнера.
    /// @param value элемент который нужно поместить в конец контейнера.
    void PushBack(const T& value) {
        Header* header = GetHeader();
        if(header->size == header->capacity) { Reserve(); }
        data[header->size] = value;
        header->size++;
    }

    /// @brief Перемещает заданное значение элемента в конец контейнера.
    /// @param value элемент который нужно переместить в конец контейнера.
    void PushBack(T&& value)
    {
        Header* header = GetHeader();
        if(header->size == header->capacity) { Reserve(); }
        data[header->size] = (T&&)value;
        header->size++;
    }

    template<typename... Args>
    T& EmplaceBack(Args&&... args) {
        Header* header = GetHeader();
        if(header->size == header->capacity) { Reserve(); }
        data[header->size] = T(std::forward<Args>(args)...); 
        return data[header->size++];
    }

    /// @brief Удаляет последний элемент контейнера.
    void PopBack() {
        Header* header = GetHeader();
        if(header->size > 0) {
            data[header->size].~T();
            header->size--;
        }
    }

    /// @brief Вставляет value в позицию index.
    /// @param value элемент, который нужно ставить.
    /// @param index индекс элемента в контейнере.
    void Insert(const T& value, u32 index) {
        Header* header = GetHeader();
        if (index >= header->size) { MERROR("Индекс за пределами этого массива! Длина: %i, индекс: %index", header->size, index); }

        if (index > header->size) { Resize(header->size + 1, value); }

        // Если не последний элемент, скопируйте остальное наружу.
        if (index != header->size - 1) {
            MemorySystem::CopyMem((data + index), (data + index + 1), header->size - 1);
        }
        header->size++;
    }

    /// @brief Вставляет в конец массива данные между начальным и конечным итератором
    /// @param begin Итератор указывающий на начало массива, данные которого нужно скопировать
    /// @param end итератор указывающий на конец массива, данные которого нужно скопировать
    template <class U>
    void Insert(U* begin, U* end) {
        u64 count = end - begin;
        if (!count) return;

        Header* header = GetHeader();
        u32& size = header->size;
        u32 capacity = header->capacity;

        if (!capacity && !size) {  Resize(count); } 
        else {
            u32 free = capacity - size;
            if (free < count) { Reserve(count - free); }
        }

        for (; begin != end; begin++, size++) { data[size] = *begin; }
    }

    /// @brief Достает выбранный элемент.
    /// @param index индекс элемента который нужно удалить.
    /// @param value указатель для хранения извлеченного элемента. 
    void PopAt(u64 index) {
        u32& size = GetHeader()->size;
        if (index >= size) MERROR("Индекс за пределами этого массива! Длина: %i, индекс: %index", size, index);

        // if (value) {
        //     *value = data[index];
        // }

        data[index].~T();
        
        // Если не последний элемент, вырезаем запись и копируем остальное внутрь. ЗАДАЧА: оптимизироваать
        if (index != size - 1) {
            MemorySystem::CopyMem(data + index, data + index + 1, (size - index - 1) * sizeof(T));
        }
        size--;
    }

    /// @brief Изменяет размер контейнера, чтобы он содержал NewSize элементов инициализируемых по умолчанию.
    void Resize(u32 NewSize) {
        Header* h = GetHeader();
        if (NewSize > h->capacity) { Reserve(NewSize); }
        h->size = NewSize;
    }

    /// @brief Изменяет размер контейнера, чтобы он содержал NewSize value элементов.
    /// @param NewSize новый размер контейнера
    void Resize(u32 NewSize, const T& value) {
        u32 capacity = Capacity();
        if(NewSize > capacity) {
            Reserve(NewSize);
            for (u32& size = GetHeader()->size; size < NewSize; size++) { data[size] = value; }
        }
    }

    /// @brief Функция перемещает данные из вектора, после чего его длина и емкость становятся равными нулю.
    /// ПРИМЕЧАНИЕ: Перемещаемые данные нужно будет удалить вручную во избежание утечки памяти
    /// @return указатель на данные
    T* MovePtr() {
        T* ptr = data;
        ShrinkToFit();
        data = nullptr;
        Header* h = GetHeader();
        h->size = h->capacity = 0;
        return ptr;
    }

    DArray& SetAllocator(LinearAllocator* allocator) {
        Destroy();
        this->allocator = allocator;
        return *this;
    }

// private:
    struct Header {
        /// @brief Количество элементов в массиве
        u32 size;
        /// @brief Выделенная память под данное количество элементов
        u32 capacity;
        AllocatorType type;
        /// @brief Размер одного элемента в байтах
        // u32 elementSize;
        /// @brief Указатель на линейный(кадровый) аллокатор
        LinearAllocator* allocator;
    } ;
    /// @brief Указатель на область памяти где хранятся элементы
    T* data;

    constexpr void* Alloc(u64 size, AllocatorType type = AllocatorType::Standart, LinearAllocator* allocator = nullptr) {
        using enum AllocatorType;
        Header* header = nullptr;
        if (allocator) {
            header = (Header*)allocator->Allocate(size);
            MemorySystem::ZeroMem(header, sizeof(Header));
            header->type = Frame;
            header->allocator = allocator;

        } else {
            if (type == Temp) {
                header = (Header*)MemorySystem::AllocateTemp(size, true);
                header->type = Temp;
            } else {
                header = (Header*)MemorySystem::Allocate(size, Memory::DArray, true);
                header->type = Standart;
            }
        }

        header->capacity = size;
        
        return (header + 1);
    };

    constexpr Header* GetHeader()       { return data ? (((Header*)data) - 1) : nullptr; }
    constexpr Header* GetHeader() const { return data ? (((Header*)data) - 1) : nullptr; }
};
