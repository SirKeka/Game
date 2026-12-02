#include "resource_loader.h"
#include "systems/resource_system.h"
#include "resources/texture.h"

// ЗАДАЧА: загрузчик ресурсов.
#define STB_IMAGE_IMPLEMENTATION
// Использовать нашу собственную файловую систему.
#define STBI_NO_STDIO
#include "vendor/stb_image.h"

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
    u8  imageDescriptor;
};
#pragma pack(pop)

bool LoadTGA(const char* filepath, ImageResourceData& ImageResourceDataOut, bool flipVertically = true);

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

bool LoadTGA(const char* filepath, ImageResourceData& ImageResourceDataOut, bool flipVertically)
{
    FileHandle f;
    if (!Filesystem::Open(filepath, FileModes::Read, true, f)) {
        MERROR("Невозможно прочитать файл: %s.", filepath);
        Filesystem::Close(f);
        return false;
    }

    // Читаем заголовок
    TGAHeader header;
    u64 BytesRead = 0;
    if (!Filesystem::Read(f, sizeof(TGAHeader), &header, BytesRead)) {
        MERROR("Невозможно прочитать файл: %s.", filepath);
        Filesystem::Close(f);
        return false;
    }

    // Поддерживаем только несжатые RGB/RGBA (2) и Grayscale (3)
    if (header.imageType != 2 && header.imageType != 3) {
        return false; // Сжатые RLE (тип 10) добавим следующим шагом
    }

    // Пропускаем необязательный блок ID после заголовка
    if (header.idLength > 0) {
        Filesystem::Seek(f, header.idLength, Filesystem::cur);
    }

    // Определяем формат и количество байт на пиксель
    u32 bytesPerPixel = header.pixelDepth / 8;
    switch (bytesPerPixel) {
    case 1:
        ImageResourceDataOut.format = PixelFormat::R8;
        break;
    case 3: 
        ImageResourceDataOut.format = PixelFormat::RGB8;
        break;
    case 4:
        ImageResourceDataOut.format = PixelFormat::RGBA8;
        break;
    
    default:
        return false;
    }

    ImageResourceDataOut.width = header.width;
    ImageResourceDataOut.height = header.height;
    u64 dataSize = header.width * header.height * bytesPerPixel;
    ImageResourceDataOut.pixels = (u8*)MemorySystem::Allocate(dataSize, Memory::Texture);

    // Читаем сырые пиксели
    if (!(Filesystem::Read(f, dataSize, ImageResourceDataOut.pixels, BytesRead))) {
        MemorySystem::Free(ImageResourceDataOut.pixels, dataSize, Memory::Texture);
        return false;
    }

    // Конвертируем BGR(A) -> RGB(A)
    if (bytesPerPixel >= 3) {
        for (u64 i = 0; i < dataSize; i += bytesPerPixel) {
            std::swap(ImageResourceDataOut.pixels[i], ImageResourceDataOut.pixels[i + 2]);
        }
    }

    // Проверяем, нужно ли перевернуть изображение по вертикали
    // В TGA бит 0x20 == 1 означает, что начало координат в левом верхнем углу
    bool isTopToBottom = (header.imageDescriptor & 0x20) != 0;
    if (isTopToBottom == flipVertically) { 
        // Если нужно привести к стандартному виду (сверху вниз), а файл записан снизу вверх
        u64 rowSize = header.width * bytesPerPixel;
        for (uint32_t y = 0; y < header.height / 2; ++y) {
            u8* rowTop = ImageResourceDataOut.pixels + y * rowSize;
            u8* rowBottom = ImageResourceDataOut.pixels + (header.height - 1 - y) * rowSize;
            std::swap_ranges(rowTop, rowTop + rowSize, rowBottom);
        }
    }

    return true;
}
