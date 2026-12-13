#ifndef COMMON_ENV_H
#define COMMON_ENV_H

#include "types.h"

#include <vector>

namespace env {

// MissionXX.env 里的一条 ENVI。贴图字段在关卡文件中为 NOTEXTURE。
struct instance {
    sstr name;
    sstr model;
    // 环境文件第三标志。11 是原点上的细节层，包内没有对应模型。
    i32 lod = 0;
    vec3f position;
    vec3f rotation;
    vec3f scale = {1.f, 1.f, 1.f};
};

// 目录里文件名是 8 位哈希时，用模型名或关卡名算出对应文件。
u32 nameHash(const sview &name);
sstr hashStem(const sview &name);

struct file {
    bool load(const sview &path, sstr *error);
    void clear();

    sstr path;
    i32 version = 0;
    std::vector<instance> instances;
};

// 细节层模型名是父模型名再接数字，例如 MPD_M01_EXTERNAL_01001。
sstr baseModel(const sview &model);

}

#endif
