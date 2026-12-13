#ifndef COMMON_EVO_H
#define COMMON_EVO_H

#include "types.h"

#include <vector>

namespace evo {

struct vertex {
    vec3f position;
    vec3f normal;
    vec2f uv;
};

struct texture {
    u32 hash = 0;
    sstr name;
};

// MATL 记录 56 字节。首字段在文件中与浮点区重叠，按位保存。
struct material {
    u32 id = 0;
    f32 color[3] = {1, 1, 1};
    f32 extra[10] = {};
};

struct mesh {
    sstr tag;
    u32 fvf = 0;
    u32 material_id = 0;
    u32 texture_hash = 0;
    // 索引区前 strip_count 个是三角形条带，随后 triangle_count 个是三角形列表。
    u32 strip_count = 0;
    u32 triangle_count = 0;
    std::vector<vertex> vertices;
    // 三角形列表，每三个索引一个面。保存时若为空，则由 triangles 生成。
    std::vector<u16> indices;
    std::vector<u32> triangles;
    // SKIN 每个顶点的主骨骼。为空表示静态网格。
    std::vector<u16> bones;
};

struct file {
    // 建立一个空模型。version 默认 64，flags 默认 3，与 mission01 中的 EOBJ 一致。
    static file create(const sview &modelName);
    // 按顶点重算包围盒、球心和半径。
    void updateBounds();
    bool load(const sview &path, sstr *error);
    // 地形文件把数字后缀层嵌在同一个 EOBJ 里。part 是内嵌模型名，例如 C04_TM01_ZONE01001。
    bool load(const sview &path, const sview &part, sstr *error);
    bool save(const sview &path, sstr *error) const;
    std::vector<u8> toBytes() const;
    void clear();

    sstr path;
    u16 version = 0;
    u16 flags = 0;
    sstr name;
    vec3f bounds_min;
    vec3f bounds_max;
    vec3f sphere_center;
    f32 sphere_radius = 0;
    std::vector<texture> textures;
    std::vector<material> materials;
    std::vector<mesh> meshes;
};

}

#endif
