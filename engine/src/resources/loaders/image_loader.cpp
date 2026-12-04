#include "resource_loader.h"
#include "systems/resource_system.h"
#include "resources/texture.h"

// ЗАДАЧА: загрузчик ресурсов.
#define STB_IMAGE_IMPLEMENTATION
// Использовать нашу собственную файловую систему.
#define STBI_NO_STDIO
#include "vendor/stb_image.h"

static void Swap(u8 a, u8 b) {
    u8 temp = a;
    a = b;
    b = temp;
}

/// @brief Меняет местами элементы одного диапазона с соответствующими элементами другого диапазона.
/// 
/// @param f1 указатель на начало первого диапазона
/// @param l1 указатель на конец первого диапазона
/// @param f1 указатель на начало второго диапазона
static void SwapRanges(u8* f1, u8* l1, u8* f2) {
    for (; f1 != l1; f1++, f2++) {
        u8 temp = *f1;
        *f1 = *f2;
        *f2 = temp;
    } 
}

#define IMAGE_EXTENSION_COUNT 4
static constexpr const char* SupportedExtensions[IMAGE_EXTENSION_COUNT] = {".tga", ".png", ".jpg", ".bmp"};

#pragma pack(push, 1)
/** @brief Любой TGA начинается со структуры ровно в 18 байт. 
 * При объявлении ее важно использовать #pragma pack(push, 1), 
 * чтобы компилятор не добавил выравнивающие байты между полями.
 * 0	1 байт	idLength	Длина текстового комментария сразу после заголовка (обычно 0).
 * 1	1 байт	colorMapType	Есть ли палитра (0 — нет, 1 — есть).
 * 2	1 байт	imageType	Тип изображения: 2 — несжатый RGB/RGBA, 3 — несжатый Grayscale, 10 — сжатый RLE.
 * 3	5 байт	colorMapSpec	Описание палитры (пропускаем, если colorMapType == 0).
 * 8	4 байта	xOrigin, yOrigin	Координаты начала (обычно 0, 0).
 * 12	2 байта	width	Ширина в пикселях (Little-Endian).
 * 14	2 байта	height	Высота в пикселях (Little-Endian).
 * 16	1 байт	pixelDepth	Бит на пиксель: 8 (Grayscale), 24 (BGR) или 32 (BGRA).
 * 17	1 байт	imageDescriptor	Бит №5 (маска 0x20) отвечает за ориентацию: 0 — снизу вверх, 1 — сверху вниз.
 */
struct TGAHeader {
    u8  idLength;
    u8  colorMapType;
    u8  imageType;
    u16 colorMapFirstEntry;
    u16 colorMapLength;
    u8  colorMapEntrySize;
    u16 xOrigin;
    u16 yOrigin;
    u16 width;
    u16 height;
    u8  pixelDepth;
    u8  ImageDescriptor;
};
#pragma pack(pop)

static bool LoadFromMemory(u8* filedata, u64 size, ImageResourceData& ImageResourceDataOut, bool flipVertically = true);

bool ResourceLoader::ImageQueryProperties(const char *ImageName, i32 &OutWidth, i32 &OutHeight, i32 &OutChannels, u32 &OutMipLevels)
{
    // Запросите у системы ресурсов "базовый путь по типу ресурса" и передайте образ.
    MString ImageBasePath = (MString&&)ResourceSystem::TypePath(eResource::Image);
    if (!ImageBasePath) {
        MERROR("Не удалось получить базовый путь к изображению. В результате не удалось получить свойства изображения.");
        return false;
    }

    const char* FormatStr = "%s%s%s";
    stbi_set_flip_vertically_on_load_thread(true);
    char FullFilePath[512];

    // Попробуйте каждое поддерживаемое расширение, чтобы проверить, существует ли файл образа.
    bool found = false;
    for (u32 i = 0; i < IMAGE_EXTENSION_COUNT; ++i) {
        MString::Format(FullFilePath, FormatStr, ImageBasePath.c_str(), ImageName, SupportedExtensions[i]);
        if (Filesystem::Exists(FullFilePath)) {
            found = true;
            break;
        }
    }
    // ImageBasePath.Destroy();

    if (!found) {
        MERROR("Не удалось найти изображение с именем '%s'.", ImageName);
        return false;
    }

    FileHandle f;
    if (!Filesystem::Open(FullFilePath, FileModes::Read, true, f)) {
        MERROR("Не удалось прочитать файл: %s.", FullFilePath);
        Filesystem::Close(f);
        return false;
    }

    u64 FileSize = 0;
    if (!Filesystem::Size(f, FileSize)) {
        MERROR("Не удалось получить размер файла: %s.", FullFilePath);
        Filesystem::Close(f);
        return false;
    }

    // Конечный результат всех операций, начиная с этого момента.
    bool FinalResult = true;

    u8 *RawData = AllocateTemp<u8>(FileSize);
    u64 BytesRead = 0;
    if (!RawData) {
        MERROR("Не удалось прочитать файл '%s'.", FullFilePath);
        Filesystem::Close(f);
        return false;
    }

    {
        bool ReadResult = Filesystem::ReadAllBytes(f, RawData, BytesRead);
        Filesystem::Close(f);

        if (!ReadResult) {
            MERROR("Не удалось прочитать файл: '%s'", FullFilePath);
            return false;
        }
    }

    if (stbi_info_from_memory(RawData, BytesRead, &OutWidth, &OutHeight, &OutChannels) == 0) {
        MERROR("Не удалось получить данные изображения из памяти.");
        return false;
    }

    // Количество уровней мип рассчитывается следующим образом: сначала берется наибольший размер (ширина или высота), 
    // вычисляется, сколько раз это число делится на 2, затем берется значение уровня пола (с округлением в меньшую сторону) 
    // и добавляется 1, представляющее базовый уровень. В результате всегда остается значение не менее 1.
    OutMipLevels = (u32)(Math::floor(Math::log2(MMAX(OutWidth, OutHeight))) + 1);

    return FinalResult;
}

bool ResourceLoader::Load(const char *name, void* params, ImageResource &OutResource)
{
    if (!name) {
        return false;
    }

    auto TypeParams = (ImageResourceParams*)params;

    const char* FormatStr = "%s/%s/%s%s";
    const PixelFormat::Value RequiredChannelCount = PixelFormat::RGBA8;
    stbi_set_flip_vertically_on_load_thread(TypeParams->FlipY);
    char FullFilePath[512]{};

    // попробуйте разные расширения
    bool found = false;
    for (u32 i = 0; i < IMAGE_EXTENSION_COUNT; ++i) {
        MString::Format(FullFilePath, FormatStr, ResourceSystem::BasePath(), TypePath.c_str(), name, SupportedExtensions[i]);
        if (Filesystem::Exists(FullFilePath)) {
            found = true;
            break;
        }
    }

    // Сначала скопируйте полный путь и имя ресурса.
    OutResource.FullPath = FullFilePath;
    OutResource.name = name;

    if (!found) {
        MERROR("Загрузчику ресурсов изображения не удалось найти файл «%s».", FullFilePath);
        return false;
    }

    FileHandle f;
    if (!Filesystem::Open(FullFilePath, FileModes::Read, true, f)) {
        MERROR("Невозможно прочитать файл: %s.", FullFilePath);
        Filesystem::Close(f);
        return false;
    }

    u64 FileSize = 0;
    if (!Filesystem::Size(f, FileSize)) {
        MERROR("Невозможно получить размер файла: %s.", FullFilePath);
        Filesystem::Close(f);
        return false;
    }

    i32 width;
    i32 height;
    i32 СhannelСount;
    // Окончательный результат всех операций с этого момента.
    bool FinalResult = false;
    
    u8* data = nullptr;
    u8* RawData = (u8*)MemorySystem::Allocate(FileSize, Memory::Array); // AllocateTemp<u8>(FileSize);
    if (!RawData) {
        MERROR("Невозможно прочитать файл «%s».", FullFilePath);
        Filesystem::Close(f);
        MemorySystem::Free(RawData, FileSize, Memory::Array);
        return false;
    }

    u64 BytesRead = 0;
    bool ReadResult = Filesystem::ReadAllBytes(f, RawData, BytesRead);
    Filesystem::Close(f);

    if (!ReadResult) {
        MERROR("Невозможно прочитать файл: '%s'", FullFilePath);
        MemorySystem::Free(RawData, FileSize, Memory::Array);
        return FinalResult;
    }

    if (BytesRead != FileSize) {
        MERROR("Размер файла, если %llu не соответствует ожидаемому: %llu", BytesRead, FileSize);
        MemorySystem::Free(RawData, FileSize, Memory::Array);
        return FinalResult;
    }

    data = stbi_load_from_memory(RawData, FileSize, &width, &height, &СhannelСount, RequiredChannelCount);

    if (!data) {
        MERROR("Загрузчику ресурсов изображения не удалось загрузить файл '%s'.", FullFilePath);
        MemorySystem::Free(RawData, FileSize, Memory::Array);
        return FinalResult;
    }

    // ЗАДАЧА: Здесь следует использовать распределитель.
    {
    ImageResourceData& image = OutResource.data;
    image.format = RequiredChannelCount;
    image.width  = width;
    image.height = height;
    image.pixels = data;
    image.MipLevels = (u8)(Math::floor(Math::log2(MMAX(width, height))) + 1);
    }
    FinalResult = true;

    MemorySystem::Free(RawData, FileSize, Memory::Array);
    
    return FinalResult;
}

void ResourceLoader::Unload(ImageResource &resource)
{
    stbi_image_free(resource.data.pixels);
    if (!ResourceUnload(resource, Memory::Texture)) {
        MWARN("ImageLoader: Выгрузка вызывается со значением nullptr для себя или ресурса.");
        return;
    }
}

// Вспомогательная функция для декодирования RLE-потока
static bool DecodeRLE(u8* data, u8* OutPixels, u64 TotalPixels, u32 BytesPerPixel) 
{
    u64 offset = 0;
    for (u64 CurrentPixel = 0, CurrentByte = 0; CurrentPixel < TotalPixels; ) {
        u8 ChunkHeader = data[offset];
        offset++;

        // Количество пикселей в текущем пакете (от 1 до 128)
        u32 count = (ChunkHeader & 0x7F) + 1;

        // Защита от поврежденных файлов (выход за пределы буфера)
        if (CurrentPixel + count > TotalPixels) return false;

        if (ChunkHeader & 0x80) {
            // RLE-пакет: берем указатель на образец пикселя прямо из памяти
            const u8* pixelPtr = data;
            offset += BytesPerPixel; // пропускаем часть данных

            for (u32 i = 0; i < count; ++i) {
                MemorySystem::CopyMem(&OutPixels[CurrentByte], pixelPtr, BytesPerPixel);
                CurrentByte += BytesPerPixel;
            }
        } else {
            // Raw-пакет: читаем count пикселей напрямую в выходной массив
            u64 BytesToCopy = count * BytesPerPixel;
            MemorySystem::CopyMem(&OutPixels[CurrentByte], data + offset, BytesToCopy);
            offset += BytesToCopy;
            CurrentByte += BytesToCopy;
        }

        CurrentPixel += count;
    }

    return true;
}

bool DecodeTGA(u8 *filedata, u64 size, ImageResourceData &ImageResourceDataOut, bool flipVertically)
{
    if (!filedata) { return false; }
    
    // Читаем заголовок
    TGAHeader& header = *(TGAHeader*)filedata;
    u64 offset = sizeof(TGAHeader);

    // Поддерживаем только несжатые RGB/RGBA (2) и Grayscale (3)
    // 2, 3 — несжатые; 10, 11 — RLE-сжатые
    bool isUncompressed = (header.imageType ==  2 || header.imageType ==  3);
    bool isRLE          = (header.imageType == 10 || header.imageType == 11);

    if (!isUncompressed && !isRLE) {
        return false; // Палитровые (1, 9) не поддерживаем
    }

    // Пропускаем необязательный блок ID после заголовка
    offset += header.idLength > 0 ? header.idLength : 0;

    // Если в TGA присутствует палитра, пропускаем ее (если она не используется)
    offset += header.colorMapType == 1 ? (header.colorMapLength * ((header.colorMapEntrySize + 7) / 8)) : 0;

    // Определяем формат и количество байт на пиксель
    u32 BytesPerPixel = header.pixelDepth / 8;
    switch (BytesPerPixel) {
    case 1: ImageResourceDataOut.format = PixelFormat::R8;
        break;
    case 3: ImageResourceDataOut.format = PixelFormat::RGB8;
        break;
    case 4: ImageResourceDataOut.format = PixelFormat::RGBA8;
        break;
    default: return false;
    }

    if (header.width == 0 || header.height == 0) return false;

    ImageResourceDataOut.width = header.width;
    ImageResourceDataOut.height = header.height;
    u64 TotalPixels = header.width * header.height;
    u64 DataSize = header.width * header.height * BytesPerPixel;
    ImageResourceDataOut.pixels = (u8*)MemorySystem::Allocate(DataSize, Memory::Texture);

    // Чтение пикселей в зависимости от типа сжатия
    if (isUncompressed) {
        MemorySystem::CopyMem(ImageResourceDataOut.pixels, filedata + offset, DataSize);
    } else if (isRLE) {
        if (!DecodeRLE(filedata + offset, ImageResourceDataOut.pixels, TotalPixels, BytesPerPixel)) {
            MemorySystem::Free(ImageResourceDataOut.pixels, DataSize, Memory::Texture);
            return false;
        }
    }

    // Конвертируем BGR(A) -> RGB(A)
    if (BytesPerPixel >= 3) {
        for (u64 i = 0; i < DataSize; i += BytesPerPixel) {
            Swap(ImageResourceDataOut.pixels[i], ImageResourceDataOut.pixels[i + 2]);
        }
    }

    // Проверяем, нужно ли перевернуть изображение по вертикали
    // В TGA бит 0x20 == 1 означает, что начало координат в левом верхнем углу
    bool isTopToBottom = (header.ImageDescriptor & 0x20) != 0;
    if (isTopToBottom == flipVertically) { 
        // Если нужно привести к стандартному виду (сверху вниз), а файл записан снизу вверх
        u64 rowSize = header.width * BytesPerPixel;
        for (u32 y = 0; y < header.height / 2; ++y) {
            u8* rowTop = ImageResourceDataOut.pixels + y * rowSize;
            u8* rowBottom = ImageResourceDataOut.pixels + (header.height - 1 - y) * rowSize;
            SwapRanges(rowTop, rowTop + rowSize, rowBottom);
        }
    }

    return true;
}

static bool IsPNG(const u8* data, u64 size) {
    if (size < 8) return false;
    static const u8 pngSignature[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
    return MemorySystem::Compare(data, pngSignature, 8);
}

bool LoadFromMemory(u8 *filedata, u64 size, ImageResourceData &ImageResourceDataOut, bool flipVertically)
{
    if (!filedata || size == 0) return {};

    if (IsPNG(filedata, size)) {
        // return DecodePNG(data, size, flipVertically); // Подключим на следующем этапе
        return {};
    }

    // У TGA нет жестких Magic Bytes в начале, поэтому проверяем его как запасной вариант
    return DecodeTGA(filedata, size, ImageResourceDataOut, flipVertically);
}
