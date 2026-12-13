#include "skel.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>

namespace {
u32 read32(const u8 *data)
{
    return static_cast<u32>(data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24));
}

f32 readFloat(const u8 *data)
{
    f32 value = 0;
    std::memcpy(&value, data, sizeof(value));
    return value;
}

sstr readName(const u8 *data, int size)
{
    int length = 0;
    while (length < size && data[length] >= 32 && data[length] < 127)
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
    if (size < 0x50) {
        if (error)
            *error = "文件过短";
        return false;
    }
    file.seekg(0);
    bytes->resize(static_cast<usz>(size));
    file.read(reinterpret_cast<char *>(bytes->data()), size);
    if (!file) {
        if (error)
            *error = "读取失败";
        return false;
    }
    return true;
}

bool boneName(const sstr &text)
{
    if (text.size() < 2 || text[0] < 'A' || (text[0] > 'Z' && text[0] < 'a') || text[0] > 'z')
        return false;
    if (text.rfind("BIP", 0) == 0 || text.rfind("BONE", 0) == 0)
        return false;
    for (char c : text) {
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                        (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-';
        if (!ok)
            return false;
    }
    return true;
}
}

bool skel::load(const sview &path, sstr *error)
{
    std::vector<u8> bytes;
    if (!readFile(path, &bytes, error))
        return false;
    const u8 *data = bytes.data();
    const usz size = bytes.size();
    const u32 fileKind = read32(data);
    const u32 nameField = read32(data + 4);
    if ((fileKind != bind && fileKind != curves) || nameField != 0x50 || read32(data + 0x48) != kMarker) {
        if (error)
            *error = "不是 skel 骨骼文件";
        return false;
    }
    const u32 count = read32(data + 0x4C);
    const int trackSize = fileKind == bind ? 0x50 : 0x54;

    std::vector<usz> starts;
    for (usz cursor = 0x50; cursor + 0x90 <= size; ) {
        const u32 recKind = read32(data + cursor);
        const u32 recField = read32(data + cursor + 4);
        if (recKind == fileKind && (recField == 0x80 || recField == 0x84)) {
            const int rel = recField == 0x80 ? 0x28 : 0x2c;
            if (boneName(readName(data + cursor + rel, 32))) {
                starts.push_back(cursor);
                cursor += 0x60;
                continue;
            }
        }
        cursor += 4;
    }
    if (starts.size() != count) {
        if (error)
            *error = "骨骼数量与文件头不符";
        return false;
    }

    skel loaded;
    loaded.path = sstr(path);
    loaded.file_kind = fileKind;
    loaded.name = readName(data + 8, 64);
    loaded.bones.resize(count);

    for (u32 index = 0; index < count; ++index) {
        const usz start = starts[index];
        const usz end = index + 1 < count ? starts[index + 1] : size;
        bone &item = loaded.bones[index];
        const int nameRel = boneName(readName(data + start + 0x28, 32)) ? 0x28 : 0x2c;
        item.name = readName(data + start + nameRel, 32);

        const u8 sig[8] = {
            static_cast<u8>(fileKind), 0, 0, 0,
            static_cast<u8>(trackSize), 0, 0, 0,
        };
        usz track = start + 0x80;
        bool foundTrack = false;
        while (track + 8 <= end) {
            if (std::memcmp(data + track, sig, 8) == 0) {
                foundTrack = true;
                break;
            }
            ++track;
        }
        if (!foundTrack)
            track = end;

        // 主名之后、曲线之前的对齐字符串是别名。眼睛还有左右眼两个 64 字节名字。
        auto acceptName = [&](const sstr &text) {
            if (text.size() < 3 || text == item.name)
                return;
            const bool tagged = text.rfind("BIP", 0) == 0 || text.rfind("BONE_", 0) == 0 ||
                                text.rfind("EYE", 0) == 0 || text.rfind("MOUTH", 0) == 0;
            if (!boneName(text) && !tagged)
                return;
            if (item.alias.empty())
                item.alias = text;
            else if (text != item.alias)
                item.parts.push_back(text);
        };
        // 类型 3 别名在 +0x84，类型 4 在 +0x88。眼睛没有 BIP/BONE 别名，左右名在哈希后 4 字节。
        const usz aliasAt = start + (fileKind == bind ? 0x84 : 0x88);
        if (aliasAt < track) {
            const sstr direct = readName(data + aliasAt, static_cast<int>(std::min<usz>(32, track - aliasAt)));
            if (direct.rfind("BIP", 0) == 0 || direct.rfind("BONE_", 0) == 0 || direct.rfind("EYE", 0) == 0 || direct.rfind("MOUTH", 0) == 0) {
                acceptName(direct);
            } else {
                if (aliasAt + 4 < track)
                    acceptName(readName(data + aliasAt + 4, 32));
                if (aliasAt + 0x44 < track)
                    acceptName(readName(data + aliasAt + 0x44, 32));
            }
        }

        for (usz cursor = track; cursor + static_cast<usz>(trackSize) <= end; cursor += trackSize) {
            if (std::memcmp(data + cursor, sig, 8) != 0)
                break;
            key frame;
            frame.time = readFloat(data + cursor + 0x18);
            frame.translation.x = readFloat(data + cursor + 0x20);
            frame.translation.y = readFloat(data + cursor + 0x24);
            frame.translation.z = readFloat(data + cursor + 0x28);
            frame.rotation[0] = readFloat(data + cursor + 0x2c);
            frame.rotation[1] = readFloat(data + cursor + 0x30);
            frame.rotation[2] = readFloat(data + cursor + 0x34);
            frame.rotation[3] = readFloat(data + cursor + 0x38);
            if (fileKind == curves) {
                frame.scale.x = readFloat(data + cursor + 0x44);
                frame.scale.y = readFloat(data + cursor + 0x48);
                frame.scale.z = readFloat(data + cursor + 0x4c);
            }
            item.keys.push_back(frame);
        }
    }

    *this = std::move(loaded);
    return true;
}

void skel::clear()
{
    path.clear();
    file_kind = 0;
    name.clear();
    bones.clear();
}

namespace {
skel::key sampleKeys(const std::vector<skel::key> &keys, f32 time)
{
    if (keys.empty())
        return {};
    if (keys.size() == 1 || time <= keys.front().time)
        return keys.front();
    if (time >= keys.back().time)
        return keys.back();
    usz hi = 1;
    while (hi + 1 < keys.size() && keys[hi].time < time)
        ++hi;
    const skel::key &a = keys[hi - 1];
    const skel::key &b = keys[hi];
    const f32 span = b.time - a.time;
    const f32 t = span > 1e-6f ? (time - a.time) / span : 0.f;
    skel::key out = a;
    out.time = time;
    out.translation.x = a.translation.x + (b.translation.x - a.translation.x) * t;
    out.translation.y = a.translation.y + (b.translation.y - a.translation.y) * t;
    out.translation.z = a.translation.z + (b.translation.z - a.translation.z) * t;
    f32 dot = a.rotation[0] * b.rotation[0] + a.rotation[1] * b.rotation[1] +
              a.rotation[2] * b.rotation[2] + a.rotation[3] * b.rotation[3];
    const f32 sign = dot < 0.f ? -1.f : 1.f;
    if (dot < 0.f)
        dot = -dot;
    for (int i = 0; i < 4; ++i)
        out.rotation[i] = a.rotation[i] + (b.rotation[i] * sign - a.rotation[i]) * t;
    const f32 length = std::sqrt(out.rotation[0] * out.rotation[0] + out.rotation[1] * out.rotation[1] +
                                 out.rotation[2] * out.rotation[2] + out.rotation[3] * out.rotation[3]);
    if (length > 1e-6f) {
        for (int i = 0; i < 4; ++i)
            out.rotation[i] /= length;
    }
    out.scale.x = a.scale.x + (b.scale.x - a.scale.x) * t;
    out.scale.y = a.scale.y + (b.scale.y - a.scale.y) * t;
    out.scale.z = a.scale.z + (b.scale.z - a.scale.z) * t;
    return out;
}
}

f32 skel::duration() const
{
    f32 end = 0;
    for (const bone &item : bones) {
        if (!item.keys.empty())
            end = std::max(end, item.keys.back().time);
    }
    return end;
}

void skel::pose(f32 time, std::vector<vec3f> *positions, std::vector<key> *samples) const
{
    positions->clear();
    positions->reserve(bones.size());
    if (samples) {
        samples->clear();
        samples->reserve(bones.size());
    }
    vec3f cursor;
    for (const bone &item : bones) {
        const key frame = sampleKeys(item.keys, time);
        cursor.x += frame.translation.x;
        cursor.y += frame.translation.y;
        cursor.z += frame.translation.z;
        positions->push_back(cursor);
        if (samples)
            samples->push_back(frame);
    }
}
