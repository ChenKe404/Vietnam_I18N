#include "evo.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <cmath>

namespace evo {
namespace {

constexpr int kNameOffset = 12;
constexpr int kNameSize = 64;
constexpr int kTextureNameSize = 64;
constexpr int kMaterialSize = 56;
constexpr int kVertexHeader = 68;
constexpr int kVertexStride = 32;

u16 read16(const u8 *data)
{
    return static_cast<u16>(data[0] | (data[1] << 8));
}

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

void write16(u8 *data, u16 value)
{
    data[0] = static_cast<u8>(value);
    data[1] = static_cast<u8>(value >> 8);
}

void write32(u8 *data, u32 value)
{
    data[0] = static_cast<u8>(value);
    data[1] = static_cast<u8>(value >> 8);
    data[2] = static_cast<u8>(value >> 16);
    data[3] = static_cast<u8>(value >> 24);
}

void writeFloat(u8 *data, f32 value)
{
    std::memcpy(data, &value, sizeof(value));
}

void appendTag(std::vector<u8> *bytes, const char *tag)
{
    bytes->insert(bytes->end(), tag, tag + 4);
}

void append32(std::vector<u8> *bytes, u32 value)
{
    const usz at = bytes->size();
    bytes->resize(at + 4);
    write32(bytes->data() + at, value);
}

void appendFloat(std::vector<u8> *bytes, f32 value)
{
    const usz at = bytes->size();
    bytes->resize(at + 4);
    writeFloat(bytes->data() + at, value);
}

void appendName(std::vector<u8> *bytes, const sstr &name, int size)
{
    const usz at = bytes->size();
    bytes->resize(at + static_cast<usz>(size), 0);
    const int length = std::min(size - 1, static_cast<int>(name.size()));
    if (length > 0)
        std::memcpy(bytes->data() + at, name.data(), static_cast<usz>(length));
}

sstr readCString(const u8 *data, int size)
{
    int length = 0;
    while (length < size && data[length] != 0 && data[length] != static_cast<u8>(0xCC))
        ++length;
    return sstr(reinterpret_cast<const char *>(data), length);
}

bool readAll(const sview &path, std::vector<u8> *bytes, sstr *error)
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
    bytes->resize(static_cast<usz>(size));
    file.seekg(0);
    if (!bytes->empty())
        file.read(reinterpret_cast<char *>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    if (!file) {
        if (error)
            *error = "读取中断 " + sstr(path);
        return false;
    }
    return true;
}

int findBytes(const std::vector<u8> &bytes, int from, const u8 *pattern, int size)
{
    const int last = static_cast<int>(bytes.size()) - size;
    for (int i = std::max(0, from); i <= last; ++i) {
        if (std::memcmp(bytes.data() + i, pattern, static_cast<usz>(size)) == 0)
            return i;
    }
    return -1;
}

int findTag(const std::vector<u8> &bytes, int from, const char *tag)
{
    const int last = static_cast<int>(bytes.size()) - 4;
    for (int i = from; i <= last; ++i) {
        if (std::memcmp(bytes.data() + i, tag, 4) == 0)
            return i;
    }
    return -1;
}

bool inBounds(const vec3f &p, const vec3f &lo, const vec3f &hi)
{
    return p.x >= lo.x - 1.5f && p.x <= hi.x + 1.5f
        && p.y >= lo.y - 1.5f && p.y <= hi.y + 1.5f
        && p.z >= lo.z - 1.5f && p.z <= hi.z + 1.5f;
}

bool unitNormal(const vec3f &n)
{
    const f32 length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    return length >= 0.9f && length <= 1.1f;
}

void appendStrip(const std::vector<u16> &indices, std::vector<u32> *triangles)
{
    for (usz i = 2; i < indices.size(); ++i) {
        const u32 a = indices[i - 2];
        const u32 b = indices[i - 1];
        const u32 c = indices[i];
        if (a == b || b == c || a == c)
            continue;
        if (i & 1) {
            triangles->push_back(b);
            triangles->push_back(a);
            triangles->push_back(c);
        } else {
            triangles->push_back(a);
            triangles->push_back(b);
            triangles->push_back(c);
        }
    }
}

void appendList(const std::vector<u16> &indices, std::vector<u32> *triangles)
{
    const usz count = indices.size() - indices.size() % 3;
    for (usz i = 0; i < count; i += 3) {
        const u32 a = indices[i];
        const u32 b = indices[i + 1];
        const u32 c = indices[i + 2];
        if (a == b || b == c || a == c)
            continue;
        triangles->push_back(a);
        triangles->push_back(b);
        triangles->push_back(c);
    }
}

bool readIndices(const u8 *data, int size, int from, int count, std::vector<u16> *indices)
{
    int bestAt = -1;
    int bestCount = 0;
    int bestTail = 1 << 30;
    const int window = size;
    for (int off = from; off + 6 <= window; off += 2) {
        int cursor = off;
        int found = 0;
        while (cursor + 2 <= window) {
            if (read16(data + cursor) >= count)
                break;
            ++found;
            cursor += 2;
        }
        if (found < 3)
            continue;
        const int tail = size - cursor;
        const bool nearEnd = tail <= 16;
        if (nearEnd && (found > bestCount || bestTail > 16)) {
            bestCount = found;
            bestAt = off;
            bestTail = tail;
        } else if (!nearEnd && bestTail > 16 && found > bestCount && off - from < 512) {
            bestCount = found;
            bestAt = off;
            bestTail = tail;
        }
    }
    indices->clear();
    if (bestAt < 0)
        return false;
    for (int i = 0; i < bestCount; ++i)
        indices->push_back(read16(data + bestAt + i * 2));
    return true;
}

bool readMesh(const std::vector<u8> &bytes, int tag, const vec3f &lo, const vec3f &hi, mesh *out)
{
    if (tag + kVertexHeader > static_cast<int>(bytes.size()))
        return false;
    const u8 *header = bytes.data() + tag;
    const u32 count = read32(header + 28);
    if (count == 0 || count > 500000)
        return false;
    int limit = static_cast<int>(bytes.size());
    for (const char *marker : {"FACE", "VBUF", "VLST", "BSPT", "DONE"}) {
        const int at = findTag(bytes, tag + 4, marker);
        if (at >= 0 && at < limit)
            limit = at;
    }

    int vertexAt = -1;
    int bestInside = -1;
    int bestDelta = 1 << 30;
    for (int delta = 8; delta <= 160; delta += 4) {
        const int base = tag + delta;
        if (base + static_cast<int>(count) * kVertexStride > limit)
            continue;
        int inside = 0;
        bool finite = true;
        bool normals = true;
        for (u32 i = 0; i < count; ++i) {
            const u8 *raw = bytes.data() + base + static_cast<int>(i) * kVertexStride;
            const vec3f position{readFloat(raw), readFloat(raw + 4), readFloat(raw + 8)};
            const vec3f normal{readFloat(raw + 12), readFloat(raw + 16), readFloat(raw + 20)};
            if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) {
                finite = false;
                break;
            }
            if (!unitNormal(normal)) {
                normals = false;
                break;
            }
            if (inBounds(position, lo, hi))
                ++inside;
        }
        if (!finite || !normals)
            continue;
        // 顶点必须落在模型包围盒内。+40 处的单位法线会把索引浮点当成顶点，拉出数千单位的尖塔。
        // 静态网格的顶点从标签后 68 字节开始，同等命中时用这个偏移。
        const int prefer = delta == 68 ? 0 : delta;
        if (inside > bestInside || (inside == bestInside && prefer < bestDelta)) {
            bestInside = inside;
            bestDelta = prefer;
            vertexAt = base;
        }
    }
    if (vertexAt < 0)
        return false;

    out->tag.assign(reinterpret_cast<const char *>(header), 4);
    out->fvf = read32(header + 12);
    out->material_id = read32(header + 16);
    out->texture_hash = read32(header + 20);
    out->strip_count = read32(header + 32);
    out->triangle_count = read32(header + 36);
    out->vertices.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const u8 *raw = bytes.data() + vertexAt + static_cast<int>(i) * kVertexStride;
        vertex &item = out->vertices[i];
        item.position = {readFloat(raw), readFloat(raw + 4), readFloat(raw + 8)};
        item.normal = {readFloat(raw + 12), readFloat(raw + 16), readFloat(raw + 20)};
        item.uv = {readFloat(raw + 24), readFloat(raw + 28)};
    }
    const int indexAt = vertexAt + static_cast<int>(count) * kVertexStride;
    readIndices(bytes.data(), limit, indexAt, static_cast<int>(count), &out->indices);
    const usz stripCount = std::min<usz>(out->strip_count, out->indices.size());
    appendStrip({out->indices.begin(), out->indices.begin() + static_cast<isz>(stripCount)}, &out->triangles);
    const usz listEnd = std::min(out->indices.size(), stripCount + out->triangle_count);
    if (listEnd > stripCount)
        appendList({out->indices.begin() + static_cast<isz>(stripCount), out->indices.begin() + static_cast<isz>(listEnd)}, &out->triangles);

    // 公告板网格在真实顶点前放一个法线为零的占位顶点。索引仍按含占位的编号，占位必须丢掉。
    if (out->vertices.size() > 1) {
        const vertex &lead = out->vertices.front();
        const bool referenced = std::any_of(out->triangles.begin(), out->triangles.end(), [](u32 index) {
            return index == 0;
        });
        if (!referenced && !unitNormal(lead.normal)) {
            out->vertices.erase(out->vertices.begin());
            for (u32 &index : out->triangles) {
                if (index > 0)
                    --index;
            }
        }
    }
    return !out->vertices.empty();
}

// 索引区是一段连续 u16，长度等于条带数加列表数，且每个值都小于顶点数。
bool indexRun(const u8 *data, int off, int need, u32 count)
{
    if (need < 3)
        return false;
    const int samples[] = {0, 1, need / 2, need - 1};
    for (int sample : samples) {
        if (read16(data + off + sample * 2) >= count)
            return false;
    }
    for (int i = 0; i < need; ++i) {
        if (read16(data + off + i * 2) >= count)
            return false;
    }
    return true;
}

struct skinJoint {
    sstr name;
    int parent = -1;
    f32 rotation[4] = {0, 0, 0, 1};
    vec3f translation;
    f32 worldRotation[4] = {0, 0, 0, 1};
    vec3f worldTranslation;
};

f32 quatDot(const f32 *a, const f32 *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
}

void quatMul(const f32 *a, const f32 *b, f32 *out)
{
    const f32 ax = a[0];
    const f32 ay = a[1];
    const f32 az = a[2];
    const f32 aw = a[3];
    const f32 bx = b[0];
    const f32 by = b[1];
    const f32 bz = b[2];
    const f32 bw = b[3];
    out[0] = aw * bx + ax * bw + ay * bz - az * by;
    out[1] = aw * by - ax * bz + ay * bw + az * bx;
    out[2] = aw * bz + ax * by - ay * bx + az * bw;
    out[3] = aw * bw - ax * bx - ay * by - az * bz;
}

vec3f quatRotate(const f32 *q, const vec3f &v)
{
    const f32 pure[4] = {v.x, v.y, v.z, 0};
    f32 mid[4];
    quatMul(q, pure, mid);
    const f32 conj[4] = {-q[0], -q[1], -q[2], q[3]};
    f32 out[4];
    quatMul(mid, conj, out);
    return {out[0], out[1], out[2]};
}

bool unitQuat(const f32 *q)
{
    const f32 length = std::sqrt(quatDot(q, q));
    return length >= 0.95f && length <= 1.05f;
}

bool identityQuat(const f32 *q)
{
    return std::fabs(q[0]) < 0.05f && std::fabs(q[1]) < 0.05f && std::fabs(q[2]) < 0.05f && std::fabs(q[3] - 1.f) < 0.05f;
}

sstr boneText(const u8 *data, int size)
{
    int length = 0;
    while (length < size && data[length] >= 32 && data[length] < 127)
        ++length;
    if (length < 2)
        return {};
    return sstr(reinterpret_cast<const char *>(data), length);
}

// MPD_SKELETON 根块的 TMDT 是每根骨骼的局部平移和旋转。骨骼号与部件序号一致。
bool loadBind(const sview &skeletonPath, std::vector<skinJoint> *joints)
{
    std::vector<u8> bytes;
    if (!readAll(skeletonPath, &bytes, nullptr) || bytes.size() < 1600)
        return false;
    const int tmdt = findTag(bytes, 0, "TMDT");
    if (tmdt < 0 || tmdt + 8 + 52 > static_cast<int>(bytes.size()))
        return false;

    std::vector<int> parts;
    int cursor = 0;
    while (cursor + 4 < static_cast<int>(bytes.size())) {
        const int at = findTag(bytes, cursor, "EOBJ");
        if (at < 0)
            break;
        parts.push_back(at);
        cursor = at + 4;
    }
    if (parts.size() < 2)
        return false;

    joints->assign(parts.size(), {});
    for (usz i = 0; i < parts.size(); ++i) {
        const int end = i + 1 < parts.size() ? parts[i + 1] : static_cast<int>(bytes.size());
        (*joints)[i].name = boneText(bytes.data() + parts[i] + 76, 40);
        sstr parent;
        for (int at = parts[i] + 80; at + 4 < end; ++at) {
            const sstr text = boneText(bytes.data() + at, 40);
            if (text.size() < 4 || text == (*joints)[i].name)
                continue;
            bool known = false;
            for (const skinJoint &item : *joints) {
                if (item.name == text) {
                    known = true;
                    break;
                }
            }
            if (!known)
                continue;
            parent = text;
            at += static_cast<int>(text.size()) - 1;
        }
        if (!parent.empty()) {
            for (usz p = 0; p < i; ++p) {
                if ((*joints)[p].name == parent)
                    (*joints)[i].parent = static_cast<int>(p);
            }
        }
    }

    const int record = tmdt + 8;
    for (usz i = 1; i < joints->size(); ++i) {
        const int at = record + static_cast<int>(i - 1) * 52;
        if (at + 52 > static_cast<int>(bytes.size()))
            return false;
        f32 marker[4];
        for (int k = 0; k < 4; ++k)
            marker[k] = readFloat(bytes.data() + at + 12 + k * 4);
        if (!identityQuat(marker))
            return false;
        skinJoint &item = (*joints)[i];
        item.translation = {readFloat(bytes.data() + at), readFloat(bytes.data() + at + 4), readFloat(bytes.data() + at + 8)};
        for (int k = 0; k < 4; ++k)
            item.rotation[k] = readFloat(bytes.data() + at + 36 + k * 4);
        if (!unitQuat(item.rotation))
            return false;
    }

    for (usz i = 0; i < joints->size(); ++i) {
        const int parent = (*joints)[i].parent;
        if (parent < 0) {
            std::memcpy((*joints)[i].worldRotation, (*joints)[i].rotation, sizeof((*joints)[i].rotation));
            (*joints)[i].worldTranslation = (*joints)[i].translation;
            continue;
        }
        const skinJoint &above = (*joints)[static_cast<usz>(parent)];
        const vec3f rotated = quatRotate(above.worldRotation, (*joints)[i].translation);
        (*joints)[i].worldTranslation = {
            above.worldTranslation.x + rotated.x,
            above.worldTranslation.y + rotated.y,
            above.worldTranslation.z + rotated.z,
        };
        quatMul(above.worldRotation, (*joints)[i].rotation, (*joints)[i].worldRotation);
    }
    return true;
}

sstr skeletonPathFor(const sview &modelPath)
{
    const fs::path model(fs::u8path(modelPath));
    const fs::path sibling = model.parent_path() / "MPD_SKELETON.evo";
    if (fs::exists(sibling))
        return sibling.u8string();
    return {};
}

void poseSkin(const std::vector<skinJoint> &joints, mesh *out)
{
    if (joints.empty() || out->bones.size() != out->vertices.size())
        return;
    for (usz i = 0; i < out->vertices.size(); ++i) {
        const u16 bone = out->bones[i];
        if (bone >= joints.size())
            continue;
        vertex &item = out->vertices[i];
        const skinJoint &joint = joints[bone];
        item.position = quatRotate(joint.worldRotation, item.position);
        item.position.x += joint.worldTranslation.x;
        item.position.y += joint.worldTranslation.y;
        item.position.z += joint.worldTranslation.z;
        item.normal = quatRotate(joint.worldRotation, item.normal);
    }
    // 骨骼号和骨架部件并不一一对应。跨骨骼的三角形会被拉成实心长柱，只保留同一根骨骼上的面。
    std::vector<u32> kept;
    kept.reserve(out->triangles.size());
    for (usz i = 0; i + 2 < out->triangles.size(); i += 3) {
        const u32 a = out->triangles[i];
        const u32 b = out->triangles[i + 1];
        const u32 c = out->triangles[i + 2];
        if (a >= out->bones.size() || b >= out->bones.size() || c >= out->bones.size())
            continue;
        if (out->bones[a] != out->bones[b] || out->bones[b] != out->bones[c])
            continue;
        kept.push_back(a);
        kept.push_back(b);
        kept.push_back(c);
    }
    out->triangles.swap(kept);
}

bool readSkin(const std::vector<u8> &bytes, int tag, const vec3f &, const vec3f &, mesh *out)
{
    if (tag + 32 > static_cast<int>(bytes.size()))
        return false;
    const u8 *header = bytes.data() + tag;
    const u32 count = read32(header + 8);
    const u32 stripCount = read32(header + 12);
    const u32 listCount = read32(header + 16);
    if (count == 0 || count > 500000)
        return false;
    const int need = static_cast<int>(stripCount + listCount);
    if (need < 3)
        return false;

    int cursor = tag + 32;
    std::vector<vertex> vertices;
    std::vector<u16> bones;
    vertices.reserve(count);
    bones.reserve(count);
    const u8 marker[4] = {0xff, 0xff, 0xff, 0xff};
    for (u32 i = 0; i < count; ++i) {
        if (cursor + 38 > static_cast<int>(bytes.size()))
            return false;
        if (read32(bytes.data() + cursor + 24) != 0xFFFFFFFFu)
            return false;
        vertex item;
        item.position = {readFloat(bytes.data() + cursor), readFloat(bytes.data() + cursor + 4), readFloat(bytes.data() + cursor + 8)};
        item.normal = {readFloat(bytes.data() + cursor + 12), readFloat(bytes.data() + cursor + 16), readFloat(bytes.data() + cursor + 20)};
        item.uv = {readFloat(bytes.data() + cursor + 28), readFloat(bytes.data() + cursor + 32)};
        if (!std::isfinite(item.position.x) || !std::isfinite(item.position.y) || !std::isfinite(item.position.z)
            || !unitNormal(item.normal))
            return false;
        vertices.push_back(item);
        bones.push_back(read16(bytes.data() + cursor + 36));
        if (i + 1 == count)
            break;
        const int next = findBytes(bytes, cursor + 28, marker, 4);
        if (next < 24)
            return false;
        const int step = next - 24 - cursor;
        // 蒙皮尾只有 42 或 46 字节两种记录。更长的间隔是误匹配。
        if (step != 42 && step != 46)
            return false;
        cursor = next - 24;
    }

    int limit = static_cast<int>(bytes.size());
    for (const char *endTag : {"SKEL", "DONE"}) {
        const int at = findTag(bytes, tag + 4, endTag);
        if (at >= 0 && at < limit)
            limit = at;
    }
    int indexAt = -1;
    const int span = limit - need * 2;
    for (int off = cursor; off <= span; off += 2) {
        if (!indexRun(bytes.data(), off, need, count))
            continue;
        indexAt = off;
        break;
    }
    if (indexAt < 0)
        return false;

    out->tag = "SKIN";
    out->strip_count = stripCount;
    out->triangle_count = listCount;
    out->vertices = std::move(vertices);
    out->bones = std::move(bones);
    out->indices.resize(static_cast<usz>(need));
    for (int i = 0; i < need; ++i)
        out->indices[static_cast<usz>(i)] = read16(bytes.data() + indexAt + i * 2);
    const usz stripUsed = std::min<usz>(out->strip_count, out->indices.size());
    std::vector<u32> raw;
    appendStrip({out->indices.begin(), out->indices.begin() + static_cast<isz>(stripUsed)}, &raw);
    const usz listEnd = std::min(out->indices.size(), stripUsed + out->triangle_count);
    if (listEnd > stripUsed)
        appendList({out->indices.begin() + static_cast<isz>(stripUsed), out->indices.begin() + static_cast<isz>(listEnd)}, &raw);
    for (usz i = 0; i + 2 < raw.size(); i += 3) {
        const u32 a = raw[i];
        const u32 b = raw[i + 1];
        const u32 c = raw[i + 2];
        if (a >= out->vertices.size() || b >= out->vertices.size() || c >= out->vertices.size())
            continue;
        out->triangles.push_back(a);
        out->triangles.push_back(b);
        out->triangles.push_back(c);
    }
    return !out->triangles.empty();
}

}

file file::create(const sview &modelName)
{
    file model;
    model.version = 64;
    model.flags = 3;
    model.name = sstr(modelName);
    return model;
}

void file::updateBounds()
{
    bool any = false;
    vec3f lo;
    vec3f hi;
    for (const mesh &item : meshes) {
        for (const vertex &point : item.vertices) {
            const vec3f &p = point.position;
            if (!any) {
                lo = hi = p;
                any = true;
                continue;
            }
            lo.x = std::min(lo.x, p.x);
            lo.y = std::min(lo.y, p.y);
            lo.z = std::min(lo.z, p.z);
            hi.x = std::max(hi.x, p.x);
            hi.y = std::max(hi.y, p.y);
            hi.z = std::max(hi.z, p.z);
        }
    }
    if (!any) {
        bounds_min = {};
        bounds_max = {};
        sphere_center = {};
        sphere_radius = 0;
        return;
    }
    bounds_min = lo;
    bounds_max = hi;
    sphere_center = {(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    const f32 dx = hi.x - lo.x;
    const f32 dy = hi.y - lo.y;
    const f32 dz = hi.z - lo.z;
    sphere_radius = std::sqrt(dx * dx + dy * dy + dz * dz) * 0.5f;
}

std::vector<u8> file::toBytes() const
{
    std::vector<u8> bytes(0x1AC, 0);
    std::memcpy(bytes.data(), "EOBJ", 4);
    write16(bytes.data() + 4, version ? version : 64);
    write16(bytes.data() + 6, flags ? flags : 3);
    const int nameLength = std::min(kNameSize - 1, static_cast<int>(name.size()));
    if (nameLength > 0)
        std::memcpy(bytes.data() + kNameOffset, name.data(), static_cast<usz>(nameLength));

    appendTag(&bytes, "TEXL");
    append32(&bytes, static_cast<u32>(textures.size()));
    if (textures.empty()) {
        append32(&bytes, 0);
        appendName(&bytes, {}, kTextureNameSize);
    } else {
        for (const texture &item : textures) {
            append32(&bytes, item.hash);
            appendName(&bytes, item.name, kTextureNameSize);
        }
    }

    appendTag(&bytes, "MATL");
    append32(&bytes, static_cast<u32>(materials.size()));
    if (materials.empty()) {
        bytes.resize(bytes.size() + kMaterialSize, 0);
        writeFloat(bytes.data() + bytes.size() - kMaterialSize + 4, 1.f);
        writeFloat(bytes.data() + bytes.size() - kMaterialSize + 8, 1.f);
        writeFloat(bytes.data() + bytes.size() - kMaterialSize + 12, 1.f);
    } else {
        for (const material &item : materials) {
            const usz at = bytes.size();
            bytes.resize(at + kMaterialSize, 0);
            write32(bytes.data() + at, item.id);
            writeFloat(bytes.data() + at + 4, item.color[0]);
            writeFloat(bytes.data() + at + 8, item.color[1]);
            writeFloat(bytes.data() + at + 12, item.color[2]);
            for (int channel = 0; channel < 10; ++channel)
                writeFloat(bytes.data() + at + 16 + channel * 4, item.extra[channel]);
        }
    }

    appendTag(&bytes, "BBOX");
    appendFloat(&bytes, bounds_min.x);
    appendFloat(&bytes, bounds_min.y);
    appendFloat(&bytes, bounds_min.z);
    appendFloat(&bytes, bounds_max.x);
    appendFloat(&bytes, bounds_max.y);
    appendFloat(&bytes, bounds_max.z);

    appendTag(&bytes, "BSPH");
    appendFloat(&bytes, sphere_center.x);
    appendFloat(&bytes, sphere_center.y);
    appendFloat(&bytes, sphere_center.z);
    appendFloat(&bytes, sphere_radius);

    appendTag(&bytes, "VBOB");
    append32(&bytes, static_cast<u32>(std::max<usz>(1, meshes.size())));

    for (const mesh &item : meshes) {
        const char *tag = item.tag.size() == 4 ? item.tag.c_str() : "VBUF";
        appendTag(&bytes, tag);
        append32(&bytes, 7);
        append32(&bytes, 0);
        append32(&bytes, item.fvf ? item.fvf : 193);
        append32(&bytes, item.material_id);
        append32(&bytes, item.texture_hash ? item.texture_hash : (textures.empty() ? 0 : textures[0].hash));
        append32(&bytes, 1);
        append32(&bytes, static_cast<u32>(item.vertices.size()));
        const u32 listCount = item.triangle_count
            ? item.triangle_count
            : static_cast<u32>(item.indices.empty() ? item.triangles.size() : item.indices.size());
        append32(&bytes, item.strip_count);
        append32(&bytes, listCount);
        bytes.resize(bytes.size() + 28, 0);
        for (const vertex &point : item.vertices) {
            vec3f normal = point.normal;
            const f32 length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
            if (length > 1.0e-8f) {
                normal.x /= length;
                normal.y /= length;
                normal.z /= length;
            } else {
                normal = {0.f, 1.f, 0.f};
            }
            appendFloat(&bytes, point.position.x);
            appendFloat(&bytes, point.position.y);
            appendFloat(&bytes, point.position.z);
            appendFloat(&bytes, normal.x);
            appendFloat(&bytes, normal.y);
            appendFloat(&bytes, normal.z);
            appendFloat(&bytes, point.uv.u);
            appendFloat(&bytes, point.uv.v);
        }
        std::vector<u16> strip = item.indices;
        if (strip.empty()) {
            for (usz face = 0; face + 2 < item.triangles.size(); face += 3) {
                strip.push_back(static_cast<u16>(item.triangles[face]));
                strip.push_back(static_cast<u16>(item.triangles[face + 1]));
                strip.push_back(static_cast<u16>(item.triangles[face + 2]));
            }
        }
        for (u16 index : strip) {
            const usz at = bytes.size();
            bytes.resize(at + 2);
            write16(bytes.data() + at, index);
        }
        appendTag(&bytes, "VSTP");
        append32(&bytes, 0);
        appendTag(&bytes, "FACE");
        append32(&bytes, 0);
        appendTag(&bytes, "VBPL");
        append32(&bytes, 0);
        append32(&bytes, 1);
        append32(&bytes, 1);
    }

    appendTag(&bytes, "BSPT");
    append32(&bytes, 0);
    appendTag(&bytes, "DONE");
    return bytes;
}

bool file::save(const sview &filePath, sstr *error) const
{
    const std::vector<u8> bytes = toBytes();
    std::ofstream out(fs::u8path(filePath), std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error)
            *error = "无法写入 " + sstr(filePath);
        return false;
    }
    if (!bytes.empty())
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        if (error)
            *error = "写入中断 " + sstr(filePath);
        return false;
    }
    return true;
}

void file::clear()
{
    path.clear();
    version = 0;
    flags = 0;
    name.clear();
    bounds_min = {};
    bounds_max = {};
    sphere_center = {};
    sphere_radius = 0;
    textures.clear();
    materials.clear();
    meshes.clear();
}

bool file::load(const sview &filePath, sstr *error)
{
    return load(filePath, {}, error);
}

bool file::load(const sview &filePath, const sview &part, sstr *error)
{
    clear();
    std::vector<u8> bytes;
    if (!readAll(filePath, &bytes, error))
        return false;
    if (bytes.size() < 0x250 || std::memcmp(bytes.data(), "EOBJ", 4) != 0) {
        if (error)
            *error = "不是 EOBJ 模型";
        return false;
    }
    int partAt = 0;
    int partEnd = static_cast<int>(bytes.size());
    if (!part.empty()) {
        partAt = -1;
        int cursor = 0;
        while (cursor + 4 < static_cast<int>(bytes.size())) {
            const int at = findTag(bytes, cursor, "EOBJ");
            if (at < 0)
                break;
            const sstr embedded = readCString(bytes.data() + at + kNameOffset, kNameSize);
            const int next = findTag(bytes, at + 4, "EOBJ");
            if (embedded == part) {
                partAt = at;
                partEnd = next < 0 ? static_cast<int>(bytes.size()) : next;
                break;
            }
            cursor = at + 4;
        }
        if (partAt < 0) {
            if (error)
                *error = "模型里没有 " + sstr(part);
            return false;
        }
        bytes = std::vector<u8>(bytes.begin() + partAt, bytes.begin() + partEnd);
    }

    path = sstr(filePath);
    if (!part.empty())
        path += "#" + sstr(part);
    version = read16(bytes.data() + 4);
    flags = read16(bytes.data() + 6);
    name = readCString(bytes.data() + kNameOffset, kNameSize);

    const int bbox = findTag(bytes, 0, "BBOX");
    if (bbox >= 0 && bbox + 28 <= static_cast<int>(bytes.size())) {
        const u8 *raw = bytes.data() + bbox + 4;
        bounds_min = {readFloat(raw), readFloat(raw + 4), readFloat(raw + 8)};
        bounds_max = {readFloat(raw + 12), readFloat(raw + 16), readFloat(raw + 20)};
    }
    const int sphere = findTag(bytes, 0, "BSPH");
    if (sphere >= 0 && sphere + 20 <= static_cast<int>(bytes.size())) {
        const u8 *raw = bytes.data() + sphere + 4;
        sphere_center = {readFloat(raw), readFloat(raw + 4), readFloat(raw + 8)};
        sphere_radius = readFloat(raw + 12);
    }

    const int texl = findTag(bytes, 0, "TEXL");
    if (texl >= 0 && texl + 8 <= static_cast<int>(bytes.size())) {
        const u32 count = read32(bytes.data() + texl + 4);
        int cursor = texl + 8;
        for (u32 i = 0; i < count; ++i) {
            if (cursor + 4 + kTextureNameSize > static_cast<int>(bytes.size()))
                break;
            texture item;
            item.hash = read32(bytes.data() + cursor);
            item.name = readCString(bytes.data() + cursor + 4, kTextureNameSize);
            textures.push_back(std::move(item));
            cursor += 4 + kTextureNameSize;
        }
    }

    const int matl = findTag(bytes, 0, "MATL");
    if (matl >= 0 && matl + 8 <= static_cast<int>(bytes.size())) {
        const u32 count = read32(bytes.data() + matl + 4);
        int cursor = matl + 8;
        for (u32 i = 0; i < count; ++i) {
            if (cursor + kMaterialSize > static_cast<int>(bytes.size()))
                break;
            material item;
            item.id = read32(bytes.data() + cursor);
            item.color[0] = readFloat(bytes.data() + cursor + 4);
            item.color[1] = readFloat(bytes.data() + cursor + 8);
            item.color[2] = readFloat(bytes.data() + cursor + 12);
            for (int channel = 0; channel < 10; ++channel)
                item.extra[channel] = readFloat(bytes.data() + cursor + 16 + channel * 4);
            materials.push_back(item);
            cursor += kMaterialSize;
        }
    }

    vec3f lo = bounds_min;
    vec3f hi = bounds_max;
    if (lo.x == 0 && lo.y == 0 && lo.z == 0 && hi.x == 0 && hi.y == 0 && hi.z == 0) {
        lo = {-1.0e8f, -1.0e8f, -1.0e8f};
        hi = {1.0e8f, 1.0e8f, 1.0e8f};
    }

    int cursor = 0;
    while (cursor + 4 < static_cast<int>(bytes.size())) {
        const int vbuf = findTag(bytes, cursor, "VBUF");
        const int vlst = findTag(bytes, cursor, "VLST");
        const int skin = findTag(bytes, cursor, "SKIN");
        int tag = -1;
        bool skinned = false;
        if (vbuf >= 0 && (vlst < 0 || vbuf <= vlst) && (skin < 0 || vbuf <= skin))
            tag = vbuf;
        else if (vlst >= 0 && (skin < 0 || vlst <= skin))
            tag = vlst;
        else {
            tag = skin;
            skinned = tag >= 0;
        }
        if (tag < 0)
            break;
        mesh item;
        const bool read = skinned ? readSkin(bytes, tag, lo, hi, &item) : readMesh(bytes, tag, lo, hi, &item);
        if (read)
            meshes.push_back(std::move(item));
        cursor = tag + 4;
    }

    bool skinned = false;
    for (const mesh &item : meshes) {
        if (!item.bones.empty())
            skinned = true;
    }
    if (skinned) {
        std::vector<skinJoint> joints;
        const sstr skeleton = skeletonPathFor(filePath);
        if (!skeleton.empty() && loadBind(skeleton, &joints)) {
            for (mesh &item : meshes) {
                if (!item.bones.empty())
                    poseSkin(joints, &item);
            }
        }
    }

    if (meshes.empty()) {
        if (error)
            *error = "模型里没有可渲染的网格";
        return false;
    }
    return true;
}

}
