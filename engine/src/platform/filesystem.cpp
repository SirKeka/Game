#include "filesystem.h"

#include "core/memory_system.h"

#include <iostream>
#include <cstring>
#include <sys/stat.h>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    
    /* Вспомогательная функция конвертации UTF-8 строки в UTF-16 (wchar_t) для Windows.
     * Выделяет память через AllocateTemp, поэтому освобождать её не нужно. */
   static inline wchar_t* file_io_utf8_to_wide(const char *utf8_str) {
       if (!utf8_str) return nullptr;
       
       /* Узнаем необходимый размер буфера в символах wchar_t (включая '\0') */
       i32 wlen = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, nullptr, 0);
       if (wlen <= 0) return nullptr;
       
       wchar_t *wstr = AllocateTemp<wchar_t>(wlen * sizeof(wchar_t));
       if (!wstr) return nullptr;
       
       if (MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, wstr, wlen) == 0) {
           return nullptr;
        }
        return wstr;
    }
#endif

bool Filesystem::Exists(const char *path)
{
    #ifdef _MSC_VER
        struct _stat buffer;
        return _stat(path, &buffer) == 0;
    #else
        struct stat buffer;
        return stat(path, &buffer) == 0;
    #endif
}
    
bool Filesystem::Open(const char *path, FileModes mode, bool binary, FileHandle &OutHandle)
{
    OutHandle.IsValid = false;
    OutHandle.handle = nullptr;
    const char * ModeStr;

    if ((mode & FileModes::Read) != 0 && (mode & FileModes::Write) != 0) {
        ModeStr = binary ? "w+b" : "w+";
    } else if ((mode & FileModes::Read) != 0 && (mode & FileModes::Write) == 0) {
        ModeStr = binary ? "rb" : "r";
    } else if ((mode & FileModes::Read) == 0 && (mode & FileModes::Write) != 0) {
        ModeStr = binary ? "wb" : "w";
    } else {
        MERROR("При попытке открыть файл был пройден недопустимый режим: '%s'", path);
        return false;
    }

    // Попытайтесь открыть файл.
    FILE* file = nullptr;
#ifdef _WIN32
    wchar_t *wpath = file_io_utf8_to_wide(path);
    wchar_t *wmode = file_io_utf8_to_wide(ModeStr);
    
    if (wpath && wmode) {
        file = _wfopen(wpath, wmode);
    }
#else
    file = fopen(path, ModeStr);
#endif

    if (!file) {
        MERROR("Ошибка при открытии файла: '%s'", path);
        return false;
    }

    OutHandle.handle = file;
    OutHandle.IsValid = true;

    return true;
}

void Filesystem::Close(FileHandle &handle)
{
    if (handle.handle) {
        fclose((FILE*)handle.handle);
        handle.handle = nullptr;
        handle.IsValid = false;
    }
}

bool Filesystem::Size(FileHandle &handle, u64 &OutSize)
{
    if (handle.handle) {
        fseek((FILE*)handle.handle, 0, SEEK_END);
        OutSize = ftell((FILE*)handle.handle);
        rewind((FILE*)handle.handle);
        return true;
    }
    return false;
}

bool Filesystem::Seek(FileHandle &handle, i64 offset, i32 origin)
{
    if (!handle.handle) { return false; }
#ifdef _WIN32
    return _fseeki64((FILE*)handle.handle, offset, origin) == 0;
#else
    return fseeko((FILE*)handle.handle, (off_t)offset, origin) == 0;
#endif
}

bool Filesystem::ReadLine(FileHandle &handle, u64 MaxLength, char **LineBuf, u64 &OutLineLength)
{
    if (handle.handle && LineBuf && MaxLength > 0) {
        char* buf = *LineBuf;
        if (fgets(buf, MaxLength, (FILE*)handle.handle) != 0) {
            OutLineLength = MString::Length(*LineBuf);
            return true;
        }
    }
    return false;
}

bool Filesystem::WriteLine(FileHandle &handle, const char *text)
{
     if (handle.handle) {
        i32 result = fputs(text, (FILE*)handle.handle);
        if (result != EOF) {
            result = fputc('\n', (FILE*)handle.handle);
        }

        // Обязательно очистите поток, чтобы он был немедленно записан в файл.
        // Это предотвращает потерю данных в случае сбоя.
        fflush((FILE*)handle.handle);
        return result != EOF;
    }
    return false;
}

bool Filesystem::Read(FileHandle &handle, u64 DataSize, void *OutData, u64 &OutBytesRead)
{
    if (handle.handle && OutData) {
        OutBytesRead = fread(OutData, 1, DataSize, (FILE*)handle.handle);
        if (OutBytesRead != DataSize) {
            return false;
        }
        return true;
    }
    return false;
}

bool Filesystem::ReadAllBytes(FileHandle &handle, u8 *OutBytes, u64 &OutBytesRead)
{
    if (handle.handle && OutBytes) {
        // Размер файла
        u64 size = 0;
        if(!Filesystem::Size(handle, size)) {
            return false;
        }

        OutBytesRead = fread(OutBytes, 1, size, (FILE*)handle.handle);
        return OutBytesRead == size;
    }
    return false;
}

bool Filesystem::ReadAllText(FileHandle &handle, char *OutText, u64 &OutBytesRead)
{
    if (handle.handle && OutText) {
        // Размер файла
        u64 size = 0;
        if(!Filesystem::Size(handle, size)) {
            return false;
        }
        OutBytesRead = fread(OutText, 1, size, (FILE*)handle.handle);
        return true; // return OutBytesRead == size;
    }
    return false;
}

bool Filesystem::Write(FileHandle &handle, u64 DataSize, const void *data, u64 &OutBytesWritten)
{
    if (handle.handle) {
        OutBytesWritten = fwrite(data, 1, DataSize, (FILE*)handle.handle);
        if (OutBytesWritten != DataSize) {
            return false;
        }
        fflush((FILE*)handle.handle);
        return true;
    }
    return false;
}
