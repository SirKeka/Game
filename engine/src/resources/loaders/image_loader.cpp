#include "resource_loader.h"
#include "systems/resource_system.h"
#include "resources/texture.h"
#include "math/math.h"

#include <vector>

// ЗАДАЧА: загрузчик ресурсов.
#define STB_IMAGE_IMPLEMENTATION
// Использовать нашу собственную файловую систему.
#define STBI_NO_STDIO
#include "vendor/stb_image.h"

#define IMAGE_EXTENSION_COUNT 4
static constexpr const char* SupportedExtensions[IMAGE_EXTENSION_COUNT] = {".tga", ".png", ".jpg", ".bmp"};

static bool LoadFromMemory(u8* FileData, u64 size, ImageResourceData& ImageResourceDataOut, bool flipVertically = true);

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

struct FileMemoryReader 
{
    const u8* data;
    u64 size;
    u64 offset;

    FileMemoryReader(const u8* data, u64 size) : data(data), size(size), offset() {}

    bool CanRead(u64 bytes) const {
        return offset + bytes <= size;
    }

    bool Skip(u64 bytes) {
        if (!CanRead(bytes)) return false;
        offset += bytes;
        return true;
    }

    bool ReadBytes(void* dst, u64 bytes) {
        if (!CanRead(bytes)) return false;
        MemorySystem::CopyMem(dst, data + offset, bytes);
        offset += bytes;
        return true;
    }

    template<typename T>
    bool Read(T& outValue) {
        return ReadBytes(&outValue, sizeof(T));
    }

    bool ReadU32BE(u32& outValue) {
        u8 b[4];
        if (!ReadBytes(b, 4)) return false;
        outValue = ((u32)b[0] << 24) |
                   ((u32)b[1] << 16) |
                   ((u32)b[2] << 8)  |
                    (u32)b[3];
        return true;
    }

    // Возвращает прямой указатель на текущую позицию (для быстрого копирования без лишних буферов)
    const u8* CurrentPtr() const { return data + offset; }
    u64 Remaining() const { return size - offset; }
};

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

// Вспомогательная функция для декодирования RLE-потока
static bool DecodeRLE(FileMemoryReader& reader, u8* OutPixels, u64 TotalPixels, u32 BytesPerPixel) 
{
    for (u64 CurrentPixel = 0, CurrentByte = 0; CurrentPixel < TotalPixels; ) {
        u8 ChunkHeader = 0;
        if (!reader.Read(ChunkHeader)) return false;
        

        // Количество пикселей в текущем пакете (от 1 до 128)
        u32 count = (ChunkHeader & 0x7F) + 1;

        // Защита от поврежденных файлов (выход за пределы буфера)
        if (CurrentPixel + count > TotalPixels) return false;

        if (ChunkHeader & 0x80) {
            // RLE-пакет: берем указатель на образец пикселя прямо из памяти
            const u8* pixelPtr = reader.CurrentPtr();
            reader.Skip(BytesPerPixel); // пропускаем часть данных

            for (u32 i = 0; i < count; ++i) {
                MemorySystem::CopyMem(&OutPixels[CurrentByte], pixelPtr, BytesPerPixel);
                CurrentByte += BytesPerPixel;
            }
        } else {
            // Raw-пакет: читаем count пикселей напрямую в выходной массив
            u64 BytesToCopy = count * BytesPerPixel;
            if (!reader.ReadBytes(&OutPixels[CurrentByte], BytesToCopy)) return false;
            CurrentByte += BytesToCopy;
        }

        CurrentPixel += count;
    }

    return true;
}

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

bool DecodeTGA(u8 *FileData, u64 size, ImageResourceData &ImageResourceDataOut, bool flipVertically)
{
    if (!FileData) { return false; }

    FileMemoryReader reader { FileData, size };
    
    // Читаем заголовок
    TGAHeader header;
    if (!reader.Read(header)) return false;

    // Поддерживаем только несжатые RGB/RGBA (2) и Grayscale (3)
    // 2, 3 — несжатые; 10, 11 — RLE-сжатые
    bool isUncompressed = (header.imageType ==  2 || header.imageType ==  3);
    bool isRLE          = (header.imageType == 10 || header.imageType == 11);

    if (!isUncompressed && !isRLE) return false; // Палитровые (1, 9) не поддерживаем

    // Пропускаем необязательный блок ID после заголовка
    if (header.idLength > 0 && !reader.Skip(header.idLength)) return false;

    // Если в TGA присутствует палитра, пропускаем ее (если она не используется)
    if (header.colorMapType == 1) {
        if (!reader.Skip(header.colorMapLength * ((header.colorMapEntrySize + 7) / 8))) return false;
    }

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
        if (!reader.ReadBytes(ImageResourceDataOut.pixels, DataSize)) return false;
    } else if (isRLE) {
        if (!DecodeRLE(reader, ImageResourceDataOut.pixels, TotalPixels, BytesPerPixel)) {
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
    bool IsTopToBottom = (header.ImageDescriptor & 0x20) != 0;
    if (IsTopToBottom == flipVertically) { 
        // Если нужно привести к стандартному виду (сверху вниз), а файл записан снизу вверх
        u64 rowSize = header.width * BytesPerPixel;
        for (u32 y = 0; y < header.height / 2; ++y) {
            u8* rowTop = ImageResourceDataOut.pixels + y * rowSize;
            u8* rowBottom = ImageResourceDataOut.pixels + (header.height - 1 - y) * rowSize;
            SwapRanges(rowTop, rowTop + rowSize, rowBottom);
        }
    }

    ImageResourceDataOut.MipLevels = (u8)(Math::floor(Math::log2(MMAX(header.width, header.height))) + 1);

    return true;
}

// Предиктор Паэта (стандартный алгоритм из спецификации PNG)
static u8 PaethPredictor(i32 a, i32 b, i32 c) 
{
    i32 p = a + b - c;
    i32 pa = Math::abs(p - a);
    i32 pb = Math::abs(p - b);
    i32 pc = Math::abs(p - c);

    if (pa <= pb && pa <= pc) return (u8)a;
    if (pb <= pc) return (u8)b;
    return (u8)c;
}

// Снятие PNG-фильтров со всех строк изображения
static bool UnfilterPNG(const DArray<u8>& rawScanlines, u8*& outPixels, u32 width, u32 height, u32 bpp) 
{
    u64 rowBytes = (u64)width * bpp;
    // Каждая строка в распакованном потоке на 1 байт длиннее (первый байт — тип фильтра)
    if (rawScanlines.Length() < height * (rowBytes + 1)) return false;

    outPixels = (u8*)MemorySystem::Allocate(height * rowBytes, Memory::Texture);

    for (u32 y = 0; y < height; ++y) {
        const u8* srcRow = &rawScanlines[y * (rowBytes + 1)];
        u8 filterType = srcRow[0];
        const u8* filteredData = srcRow + 1;

        u8* dstRow = &outPixels[y * rowBytes];
        const u8* prevRow = (y > 0) ? &outPixels[(y - 1) * rowBytes] : nullptr;

        for (u64 i = 0; i < rowBytes; ++i) {
            u8 x = filteredData[i];
            u8 a = (i >= bpp) ? dstRow[i - bpp] : 0;
            u8 b = prevRow ? prevRow[i] : 0;
            u8 c = (prevRow && i >= bpp) ? prevRow[i - bpp] : 0;

            switch (filterType) {
                case 0: // None
                    dstRow[i] = x;
                    break;
                case 1: // Sub
                    dstRow[i] = x + a;
                    break;
                case 2: // Up
                    dstRow[i] = x + b;
                    break;
                case 3: // Average
                    dstRow[i] = x + (u8)((i32)a + (i32)b / 2);
                    break;
                case 4: // Paeth
                    dstRow[i] = x + PaethPredictor(a, b, c);
                    break;
                default:
                    return false; // Неизвестный тип фильтра
            }
        }
    }

    return true;
}

class BitReader {
public:
    const u8* m_data;
    u64 m_size;
    u64 m_bytePos;
    u32 m_bitBuffer;
    u32 m_bitCount;
    bool m_error = false;

    BitReader(const u8* data, u64 size) : m_data(data), m_size(size), m_bytePos(), m_bitBuffer(), m_bitCount() {}

    u32 ReadBits(u32 count) {
        if (count == 0) return 0;
        while (m_bitCount < count) {
            if (m_bytePos >= m_size) {
                m_error = true;
                return 0;
            }
            m_bitBuffer |= static_cast<u32>(m_data[m_bytePos++]) << m_bitCount;
            m_bitCount += 8;
        }
        u32 result = m_bitBuffer & ((1U << count) - 1);
        m_bitBuffer >>= count;
        m_bitCount -= count;
        return result;
    }

    void AlignToByte() {
        u32 discard = m_bitCount % 8;
        m_bitBuffer >>= discard;
        m_bitCount -= discard;
    }

    bool HasError() const { return m_error; }

};

// Каноническое дерево Хаффмана (без динамической памяти)
class HuffmanTree {
public:
    static constexpr u32 MAX_BITS = 15;
    static constexpr u32 MAX_SYMBOLS = 288;

    u16 m_count[MAX_BITS + 1]{};
    u16 m_symbols[MAX_SYMBOLS]{};
    u32 m_numSymbols = 0;

    bool Build(const u8* codeLengths, u32 numSymbols) {
        u16 count[MAX_BITS + 1]{};
        u16 nextCode[MAX_BITS + 1]{};

        // Подсчитываем количество кодов каждой длины
        for (u32 i = 0; i < numSymbols; ++i) {
            if (codeLengths[i] > MAX_BITS) return false;
            count[codeLengths[i]]++;
        }
        count[0] = 0;

        // Вычисляем начальные коды для каждой битовой длины (RFC 1951, п. 3.2.2)
        u16 code = 0;
        for (u32 bits = 1; bits <= MAX_BITS; ++bits) {
            code = static_cast<u16>((code + count[bits - 1]) << 1);
            nextCode[bits] = code;
        }

        // Сохраняем плоские таблицы для быстрого декодирования
        m_numSymbols = 0;
        MemorySystem::CopyMem(m_count, count, MAX_BITS + 1);
        for (u32 len = 1; len <= MAX_BITS; ++len) {
            for (u32 sym = 0; sym < numSymbols; ++sym) {
                if (codeLengths[sym] == len) {
                    m_symbols[m_numSymbols++] = (u16)sym;
                }
            }
        }
        return true;
    }

    // Декодирует следующий символ из битового потока (коды Хаффмана идут MSB-first)
    int DecodeSymbol(BitReader& reader) const {
        int code = 0;
        int first = 0;
        int index = 0;

        for (u32 len = 1; len <= MAX_BITS; ++len) {
            code = (code << 1) | static_cast<int>(reader.ReadBits(1));
            if (reader.HasError()) return -1;

            int count = m_count[len];
            if (code - first < count) {
                return m_symbols[index + (code - first)];
            }
            index += count;
            first = (first + count) << 1;
        }
        return -1; // Некорректный код в потоке
    }
};

// Таблицы стандарта DEFLATE (RFC 1951)
static constexpr u16 LENGTH_BASE[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static constexpr u8 LENGTH_EXTRA[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};

static constexpr u16 DIST_BASE[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577
};
static constexpr u8 DIST_EXTRA[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

// Порядок чтения длин кодов для динамического заголовка
static constexpr u8 CL_ORDER[19] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

// Декодирование одного сжатого блока (Хаффман + LZ77)
static bool DecodeCompressedBlock(BitReader& reader, const HuffmanTree& litLenTree, const HuffmanTree& distTree, DArray<u8>& out) 
{
    while (true) {
        i32 sym = litLenTree.DecodeSymbol(reader);
        if (sym < 0) return false;

        if (sym < 256) {
            // Обычный литерал (байт)
            out.PushBack(sym);
        } else if (sym == 256) {
            // Маркер конца блока
            return true;
        } else if (sym <= 285) {
            // LZ77 ссылка: (Длина, Смещение назад)
            u32 lenIdx = (u32)(sym - 257);
            u32 length = LENGTH_BASE[lenIdx] + reader.ReadBits(LENGTH_EXTRA[lenIdx]);

            i32 distSym = distTree.DecodeSymbol(reader);
            if (distSym < 0 || distSym >= 30) return false;

            u32 distance = DIST_BASE[distSym] + reader.ReadBits(DIST_EXTRA[distSym]);
            if (reader.HasError() || distance == 0 || distance > out.Length()) return false;

            // Копируем строго по 1 байту (длина может превышать дистанцию!)
            u64 srcPos = out.Length() - distance;
            for (u32 i = 0; i < length; ++i) {
                out.PushBack(out[srcPos + i]);
            }
        } else {
            return false;
        }
    }
}

#pragma region Построение таблиц для статических (BTYPE=1) и динамических (BTYPE=2) блоков
static bool BuildStaticTrees(HuffmanTree& litLenTree, HuffmanTree& distTree) {
    u8 litLengths[288];
    for (i32 i = 0; i <= 143; ++i) litLengths[i] = 8;
    for (i32 i = 144; i <= 255; ++i) litLengths[i] = 9;
    for (i32 i = 256; i <= 279; ++i) litLengths[i] = 7;
    for (i32 i = 280; i <= 287; ++i) litLengths[i] = 8;

    u8 distLengths[32];
    std::memset(distLengths, 5, sizeof(distLengths));

    return litLenTree.Build(litLengths, 288) && distTree.Build(distLengths, 32);
}

static bool BuildDynamicTrees(BitReader& reader, HuffmanTree& litLenTree, HuffmanTree& distTree) {
    u32 hlit  = reader.ReadBits(5) + 257; // Кол-во кодов литералов/длин (257..286)
    u32 hdist = reader.ReadBits(5) + 1;   // Кол-во кодов дистанций (1..32)
    u32 hclen = reader.ReadBits(4) + 4;   // Кол-во кодов для распаковки таблиц (4..19)
    if (reader.HasError() || hlit > 286 || hdist > 32) return false;

    // Читаем длины кодов для служебного дерева
    u8 clLengths[19]{};
    for (u32 i = 0; i < hclen; ++i) {
        clLengths[CL_ORDER[i]] = (u8)reader.ReadBits(3);
    }
    if (reader.HasError()) return false;

    HuffmanTree clTree;
    if (!clTree.Build(clLengths, 19)) return false;

    // 2. Распаковываем длины кодов для основных деревьев (litLen + dist)
    u32 totalCodes = hlit + hdist;
    DArray<u8> codeLengths{ totalCodes, 0 };
    u32 i = 0;

    while (i < totalCodes) {
        int sym = clTree.DecodeSymbol(reader);
        if (sym < 0) return false;

        if (sym <= 15) {
            codeLengths[i++] = (u8)sym;
        } else if (sym == 16) {
            // Повторить предыдущую длину 3..6 раз
            if (i == 0) return false;
            u32 repeat = reader.ReadBits(2) + 3;
            u8 prev = codeLengths[i - 1];
            if (i + repeat > totalCodes) return false;
            for (u32 r = 0; r < repeat; ++r) codeLengths[i++] = prev;
        } else if (sym == 17) {
            // Повторить ноль 3..10 раз
            u32 repeat = reader.ReadBits(3) + 3;
            if (i + repeat > totalCodes) return false;
            for (u32 r = 0; r < repeat; ++r) codeLengths[i++] = 0;
        } else if (sym == 18) {
            // Повторить ноль 11..138 раз
            u32 repeat = reader.ReadBits(7) + 11;
            if (i + repeat > totalCodes) return false;
            for (u32 r = 0; r < repeat; ++r) codeLengths[i++] = 0;
        } else {
            return false;
        }
    }

    if (reader.HasError()) return false;
    return litLenTree.Build(codeLengths.Data(), hlit) &&
           distTree.Build(codeLengths.Data() + hlit, hdist);
}
#pragma endregion

// Главная функция распаковки Zlib + DEFLATE
bool InflateZlib(const u8* compressedData, u64 compressedSize, DArray<u8>& outDecompressed) 
{
    // Минимум: 2 байта заголовка zlib + 4 байта контрольной суммы Adler32 в конце
    if (!compressedData || compressedSize < 6) return false;

    // Проверяем заголовок zlib (RFC 1950)
    u8 cmf = compressedData[0];
    u8 flg = compressedData[1];

    // Метод сжатия должен быть 8 (DEFLATE), и контрольная проверка заголовка кратна 31
    if ((cmf & 0x0F) != 8) return false;
    if ((((u32)cmf << 8) + flg) % 31 != 0) return false;

    // Флаг FDICT (бит 5) в PNG не используется
    if (flg & 0x20) return false;
    // Запускаем BitReader поверх чистого потока DEFLATE (без 2 байт в начале и 4 в конце)
    BitReader reader(compressedData + 2, compressedSize - 6);
    bool isFinal = false;
    while (!isFinal) {
        isFinal = (reader.ReadBits(1) == 1);
        u32 blockType = reader.ReadBits(2);
        if (reader.HasError()) return false;
        if (blockType == 0) {
            // Блок без сжатия
            reader.AlignToByte();
            u16 len  = (u16)reader.ReadBits(16);
            u16 nlen = (u16)reader.ReadBits(16);
            if (reader.HasError() || (len ^ 0xFFFF) != nlen) return false;
            for (u16 i = 0; i < len; ++i) {
                u8 byte = (u8)reader.ReadBits(8);
                if (reader.HasError()) return false;
                outDecompressed.PushBack(byte);
            }
        } else if (blockType == 1) {
            // Статические коды Хаффмана
            HuffmanTree litLenTree, distTree;
            if (!BuildStaticTrees(litLenTree, distTree)) return false;
            if (!DecodeCompressedBlock(reader, litLenTree, distTree, outDecompressed)) return false;
        } else if (blockType == 2) {
            // Динамические коды Хаффмана
            HuffmanTree litLenTree, distTree;
            if (!BuildDynamicTrees(reader, litLenTree, distTree)) return false;
            if (!DecodeCompressedBlock(reader, litLenTree, distTree, outDecompressed)) return false;
        } else {
            return false; // Зарезервированный тип блока (3) — ошибка
        }
    }
    return true;
}

// ЗАДАЧА: Оптимизировать скорость `Inflate` через таблицы быстрого поиска (Lookup Tables), чтобы декодировать коды Хаффмана за 1 такт вместо побитового цикла
// ЗАДАЧА: Добавить поддержку палитровых PNG (`colorType == 3`, чанк `PLTE`), в которых часто сохраняют UI-иконки и пиксель-арт
bool DecodePNG(const u8* data, u64 size, ImageResourceData &ImageResourceDataOut, bool flipVertically) 
{
    FileMemoryReader reader { data, size };
    
    // 1. Пропускаем 8-байтную сигнатуру PNG (уже проверили в IsPNG)
    if (!reader.Skip(8)) return false;

    u32 width = 0, height = 0;
    u8 bitDepth = 0, colorType = 0, interlace = 0;
    bool hasIHDR = false;

    DArray<u8> compressedStream;

    // Читаем чанки до конца файла или чанка IEND
    while (reader.Remaining() >= 12) {
        u32 chunkLength = 0;
        char chunkType[4];

        if (!reader.ReadU32BE(chunkLength)) return false;
        if (!reader.ReadBytes(chunkType, 4)) return false;
        if (!reader.CanRead(chunkLength + 4)) return false; // Данные чанка + 4 байта CRC

        if (MemorySystem::Compare(chunkType, "IHDR", 4)) {
            if (chunkLength < 13) return {};
            reader.ReadU32BE(width);
            reader.ReadU32BE(height);
            reader.Read(bitDepth);
            reader.Read(colorType);
            
            u8 compression = 0, filter = 0;
            reader.Read(compression);
            reader.Read(filter);
            reader.Read(interlace);

            // Пропускаем оставшиеся байты чанка (если есть) и 4 байта CRC
            reader.Skip((chunkLength - 13) + 4);

            // Для движка поддерживаем стандартные 8-битные непрогрессивные PNG
            if (width == 0 || height == 0 || bitDepth != 8 || compression != 0 || filter != 0 || interlace != 0) {
                return {};
            }
            hasIHDR = true;
        }
        else if (MemorySystem::Compare(chunkType, "IDAT", 4)) {
            if (!hasIHDR) return {};
            // Склеиваем сжатые данные из всех чанков IDAT в один буфер
            const u8* chunkData = reader.CurrentPtr();
            compressedStream.Insert(chunkData, chunkData + chunkLength);
            reader.Skip(chunkLength + 4); // Данные + CRC
        }
        else if (MemorySystem::Compare(chunkType, "IEND", 4)) {
            break; // Конец изображения
        }
        else {
            // Пропускаем необязательные чанки (gAMA, sRGB, tEXt, pHYs и т.д.) + CRC
            reader.Skip(chunkLength + 4);
        }
    }

    if (!hasIHDR || compressedStream.Length() == 0) return false;

    // Определяем формат пикселей по colorType
    ImageResourceDataOut.width = width;
    ImageResourceDataOut.height = height;
    u32 bpp = 0;

    switch (colorType) {
        case 0: ImageResourceDataOut.format = PixelFormat::R8;    bpp = 1; break; // Grayscale
        case 2: ImageResourceDataOut.format = PixelFormat::RGB8;  bpp = 3; break; // RGB
        case 6: ImageResourceDataOut.format = PixelFormat::RGBA8; bpp = 4; break; // RGBA
        default: return false; // Палитровые (3) и Grayscale+Alpha (4) при желании можно добавить позже
    }

    // Распаковываем zlib / DEFLATE поток (Этап В)
    DArray<u8> rawScanlines;
    rawScanlines.Reserve(height * (width * bpp + 1)); // Заранее выделяем память для скорости
    if (!InflateZlib(compressedStream.Data(), compressedStream.Length(), rawScanlines)) {
        return false;
    }

    // Снимаем фильтры PNG и записываем чистые пиксели
    if (!UnfilterPNG(rawScanlines, ImageResourceDataOut.pixels, width, height, bpp)) {
        return false;
    }

    // Если нужен переворот по вертикали (например, для OpenGL)
    if (flipVertically) {
        u64 rowSize = width * bpp;
        for (u32 y = 0; y < height / 2; ++y) {
            u8* rowTop = ImageResourceDataOut.pixels + y * rowSize;
            u8* rowBottom = ImageResourceDataOut.pixels + (height - 1 - y) * rowSize;
            SwapRanges(rowTop, rowTop + rowSize, rowBottom);
        }
    }

    ImageResourceDataOut.MipLevels = (u8)(Math::floor(Math::log2(MMAX(width, height))) + 1);

    return true;
}

static bool IsPNG(const u8* data, u64 size) {
    if (size < 8) return false;
    static const u8 pngSignature[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
    return MemorySystem::Compare(data, pngSignature, 8);
}

[[maybe_unused]]bool LoadFromMemory(u8 *FileData, u64 size, ImageResourceData &ImageResourceDataOut, bool flipVertically)
{
    if (!FileData || size == 0) return false;

    if (IsPNG(FileData, size)) {
        return DecodePNG(FileData, size, ImageResourceDataOut, flipVertically);
    }

    // У TGA нет жестких Magic Bytes в начале, поэтому проверяем его как запасной вариант
    return DecodeTGA(FileData, size, ImageResourceDataOut, flipVertically);
}
