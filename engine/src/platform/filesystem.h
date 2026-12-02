#pragma once

#include "defines.h"

//ЗАДАЧА: переписать

// Содержит дескриптор файла.
struct FileHandle {
    // Непрозрачный дескриптор для внутреннего дескриптора файла.
    void* handle;
    bool IsValid;
};

enum class FileModes {
    Read = 0x1,
    Write = 0x2
};

MINLINE constexpr i32
operator&(FileModes x, FileModes y)
{
  return /*static_cast<FileModes>*/
    (static_cast<i32>(x) & static_cast<i32>(y));
}

// constexpr 

/// @brief Если func возвращает false, закрывает предоставленный дескриптор файла и регистрирует ошибку. 
/// Также возвращает false, поэтому вызывающая функция должна возвращать логическое значение. Вызывающий файл должен #include "core/logger.h".
/// @param func Функция, результатом которой является логическое значение.
/// @param handle Дескриптор файла, который должен быть закрыт при ложном результате функции.
/// @returns False, если предоставленная функция завершается неудачей.
#define CLOSE_IF_FAILED(func, handle)           \
    if (!func) {                                \
        MERROR("Операция с файлом не удалась.");\
        Filesystem::Close(handle);              \
        return false;                           \
    }

namespace Filesystem 
{
    constexpr i32 cur = 1;
    constexpr i32 end = 2;
    constexpr i32 set = 0;

    /// Проверяет, существует ли файл с заданным путем.
    /// param path путь к файлу, который необходимо проверить.
    /// returns true, если существует; в противном случае false.
    MAPI bool Exists(const char* path);

    /// Попытайтесь открыть файл, расположенный по адресу path.
    /// @param path путь к файлу, который нужно открыть. ПРИМЕЧАНИЕ: поддерживается строки в кодировке UTF8
    /// @param mode Флаги режима для файла при открытии (чтение/запись). Смотрите перечисление FileModes в filesystem.h.
    /// @param binary указывает, следует ли открывать файл в двоичном режиме.
    /// @param OutHandle указатель на структуру FileHandle, которая содержит информацию о дескрипторе.
    /// @returns true, если открыто успешно; в противном случае false.
    MAPI bool Open(const char* path, FileModes mode, bool binary, FileHandle& OutHandle);

    /// Закрывает предоставленный дескриптор файла.
    /// @param handle указатель на структуру FileHandle, которая содержит дескриптор, подлежащий закрытию.
    MAPI void Close(FileHandle& handle);

    /// @brief Пытается прочитать размер файла, к которому прикреплен дескриптор.
    /// @param handle Дескриптор файла.
    /// @param OutSize Указатель на размер файла.
    /// @return true, если открыто успешно; в противном случае false.
    MAPI bool Size(FileHandle& handle, u64& OutSize);

    /// @brief Перемещает указатель чтения во входном файловом потоке на заданную позицию.
    /// Это позволяет читать данные из произвольного места файла без последовательного перебора с самого начала.
    /// @param handle ссылка на структуру FileHandle.
    /// @param offset смещение в байтах
    /// @param origin точка отсчета
    /// @return true, если открыто успешно; в противном случае false.
    MAPI bool Seek(FileHandle& handle, i64 offset, i32 origin);

    /// Считывает до новой строки или EOF. Выделяет *LineBuf, который должен быть освобожден вызывающей стороной.
    /// @param handle ссылка на структуру FileHandle.
    /// @param LineBuf указатель на массив символов, который будет выделен и заполнен этим методом.
    /// @returns true в случае успеха; в противном случае false.
    MAPI bool ReadLine(FileHandle& handle, u64 MaxLength, char** LineBuf, u64& OutLineLength);
 
    /// Записывает текст в предоставленный файл, добавляя после этого '\n'.
    /// @param handle указатель на структуру FileHandle.
    /// @param text текст, который должен быть написан.
    /// @returns true в случае успеха; в противном случае false.
    MAPI bool WriteLine(FileHandle& handle, const char* text);

    /// Считывает данные размером до DataSize в OutBytesRead. 
    /// Выделяет *OutData, который должен быть освобожден вызывающей стороной.
    /// @param handle указатель на структуру FileHandle.
    /// @param DataSize количество байт для чтения.
    /// @param OutData указатель на блок памяти, который будет заполнен этим методом.
    /// @param OutBytesRead указатель на число, которое будет заполнено количеством байт, фактически считанных из файла.
    /// @returns true в случае успеха; в противном случае false.
    MAPI bool Read(FileHandle& handle, u64 DataSize, void* OutData, u64& OutBytesRead);

    /// Считывает все байты данных в OutBytes. 
    /// @param handle указатель на структуру FileHandle.
    /// @param OutBytes указатель на массив байтов, который будет выделен и заполнен этим методом.
    /// @param OutBytesRead указатель на число, которое будет заполнено количеством байт, фактически считанных из файла.
    /// @returns true в случае успеха; в противном случае false.
    MAPI bool ReadAllBytes(FileHandle& handle, u8* OutBytes, u64& OutBytesRead);
    MAPI bool ReadAllText(FileHandle& handle, char* OutText, u64& OutBytesRead);
 
    /// Записывает предоставленные данные в файл.
    /// @param handle Указатель на структуру FileHandle.
    /// @param DataSize pазмер данных в байтах.
    /// @param data данные, подлежащие записи.
    /// @param OutBytesWritten указатель на число, которое будет заполнено количеством байт, фактически записанных в файл.
    /// @returns true в случае успеха; в противном случае false.
    MAPI bool Write(FileHandle& handle, u64 DataSize, const void* data, u64& OutBytesWritten);
} // namespace Filesystem
