#ifndef SKEL_H
#define SKEL_H

#include "types.h"

#include <vector>

// mission01 的独立 .skel。类型 3 是绑定姿势，类型 4 是同一骨骼上的动画曲线。
class skel
{
public:
    enum kind : u32 {
        bind = 3,
        curves = 4,
    };

    struct key {
        f32 time = 0;
        vec3f translation;
        // x, y, z, w。文件里的单位四元数。
        f32 rotation[4] = {0, 0, 0, 1};
        vec3f scale{1.f, 1.f, 1.f};
    };

    struct bone {
        sstr name;
        sstr alias;
        // 眼睛骨骼额外带 EYELEFT / EYERIGHT，各占 64 字节。
        std::vector<sstr> parts;
        std::vector<key> keys;
    };

    skel() = default;

    bool load(const sview &path, sstr *error);
    void clear();

    // 按时间采样每根骨骼的平移，再按文件顺序累加。没有父子索引。
    void pose(f32 time, std::vector<vec3f> *positions, std::vector<key> *samples = nullptr) const;
    f32 duration() const;

    sstr path;
    u32 file_kind = 0;
    sstr name;
    std::vector<bone> bones;

private:
    static constexpr u32 kMarker = 0x2C60D7EB;
};

#endif
