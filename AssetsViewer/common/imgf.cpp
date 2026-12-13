#include "imgf.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace {
constexpr int kHeaderSize = 284;
constexpr int kRecordSize = 272;
constexpr int kRectOffset = 260;
constexpr int kNameOffset = 2;

u16 read16(const u8 *data)
{
    return static_cast<u16>(data[0] | (data[1] << 8));
}

void write16(u8 *data, u16 value)
{
    data[0] = static_cast<u8>(value);
    data[1] = static_cast<u8>(value >> 8);
}

sstr readCString(const u8 *data, int size)
{
    int length = 0;
    while (length < size && data[length] != 0)
        ++length;
    return sstr(reinterpret_cast<const char *>(data), length);
}

bool readFile(const sview &path, std::vector<u8> *bytes, sstr *error)
{
    std::ifstream file(fs::u8path(path), std::ios::binary);
    if (!file) {
        if (error)
            *error = "无法打开 " + sstr(path);
        return false;
    }
    file.seekg(0, std::ios::end);
    const auto size = file.tellg();
    if (size < 0) {
        if (error)
            *error = "无法读取 " + sstr(path);
        return false;
    }
    bytes->resize(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!bytes->empty())
        file.read(reinterpret_cast<char *>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    if (!file) {
        if (error)
            *error = "无法读取 " + sstr(path);
        return false;
    }
    return true;
}
}

namespace imgf {

void sprite::writeRect()
{
    if (record.size() < static_cast<std::size_t>(kRectOffset + 8))
        record.resize(kRecordSize);
    write16(record.data() + kRectOffset, x);
    write16(record.data() + kRectOffset + 2, y);
    write16(record.data() + kRectOffset + 4, w);
    write16(record.data() + kRectOffset + 6, h);
}

bool file::load(const sview &filePath, sstr *error)
{
    std::vector<u8> blob;
    if (!readFile(filePath, &blob, error))
        return false;
    if (blob.size() < static_cast<std::size_t>(kHeaderSize)
        || std::memcmp(blob.data(), "imgf", 4) != 0) {
        if (error)
            *error = "not an imgf page";
        return false;
    }

    const u16 count = read16(blob.data() + 6);
    const std::size_t expected = static_cast<std::size_t>(kHeaderSize) + static_cast<std::size_t>(count) * kRecordSize;
    if (blob.size() < expected) {
        if (error)
            *error = "imgf 长度不足";
        return false;
    }

    version = read16(blob.data() + 4);
    color_bits = read16(blob.data() + 8);
    flags = read16(blob.data() + 10);
    page_name = readCString(blob.data() + 12, 64);
    header.assign(blob.begin(), blob.begin() + kHeaderSize);
    sprites.clear();
    sprites.reserve(count);
    for (int index = 0; index < count; ++index) {
        sprite sprite;
        sprite.index = index;
        const auto begin = blob.begin() + kHeaderSize + index * kRecordSize;
        sprite.record.assign(begin, begin + kRecordSize);
        sprite.name = readCString(sprite.record.data() + kNameOffset, kRecordSize - kNameOffset);
        sprite.x = read16(sprite.record.data() + kRectOffset);
        sprite.y = read16(sprite.record.data() + kRectOffset + 2);
        sprite.w = read16(sprite.record.data() + kRectOffset + 4);
        sprite.h = read16(sprite.record.data() + kRectOffset + 6);
        sprites.push_back(std::move(sprite));
    }
    path = filePath;
    return true;
}

std::vector<u8> file::toBytes() const
{
    std::vector<u8> out = header;
    if (out.size() < static_cast<std::size_t>(kHeaderSize))
        out.resize(kHeaderSize);
    if (header.empty()) {
        std::memcpy(out.data(), "imgf", 4);
        write16(out.data() + 4, version);
        write16(out.data() + 8, color_bits);
        write16(out.data() + 10, flags);
        std::memcpy(out.data() + 12, page_name.data(), std::min<std::size_t>(page_name.size(), 63));
    }
    write16(out.data() + 6, static_cast<u16>(sprites.size()));
    for (const sprite &sprite : sprites) {
        std::vector<u8> record = sprite.record;
        if (record.size() < static_cast<std::size_t>(kRecordSize))
            record.resize(kRecordSize);
        if (sprite.record.empty())
            std::memcpy(record.data() + kNameOffset, sprite.name.data(),
                        std::min<std::size_t>(sprite.name.size(), kRectOffset - kNameOffset - 1));
        write16(record.data() + kRectOffset, sprite.x);
        write16(record.data() + kRectOffset + 2, sprite.y);
        write16(record.data() + kRectOffset + 4, sprite.w);
        write16(record.data() + kRectOffset + 6, sprite.h);
        out.insert(out.end(), record.begin(), record.end());
    }
    return out;
}

bool file::save(const sview &filePath, sstr *error) const
{
    if (sprites.size() > 65535 || (header.empty() && page_name.size() > 63) ||
        std::any_of(sprites.begin(), sprites.end(), [](const sprite &item) {
            return item.record.empty() && item.name.size() > kRectOffset - kNameOffset - 1;
        })) {
        if (error)
            *error = "数据超出 imgf 格式限制";
        return false;
    }
    const std::vector<u8> bytes = toBytes();
    std::ofstream file(fs::u8path(filePath), std::ios::binary);
    if (!file) {
        if (error)
            *error = "无法写入 " + sstr(filePath);
        return false;
    }
    if (!bytes.empty())
        file.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!file) {
        if (error)
            *error = "无法写入 " + sstr(filePath);
        return false;
    }
    return true;
}

void file::scaleRects(double factor)
{
    const auto scale = [factor](u16 value, int minimum) {
        const long rounded = std::lround(static_cast<double>(value) * factor);
        return static_cast<u16>(std::clamp(rounded, static_cast<long>(minimum), 65535L));
    };
    for (sprite &sprite : sprites) {
        sprite.x = scale(sprite.x, 0);
        sprite.y = scale(sprite.y, 0);
        sprite.w = scale(sprite.w, 1);
        sprite.h = scale(sprite.h, 1);
        sprite.writeRect();
    }
}

}
