#ifndef IMGR_H
#define IMGR_H
#include "types.h"

namespace imgr {

struct header {
    u8 version = 0; // 格式版本号
    u8 flags = 0;
    u32 count = 0;  // 精灵个数
    sstr image;     // 关联的图像文件名, 仅名称, 无上级目录
};

struct sprite {
    sstr name;      // 精灵名称
    vec2<u16> show; // 显示大小
    box<u16> rc;    // 源图矩形框
};

using data = std::vector<u8>;

struct file : public std::vector<sprite>
{
    bool load(const sview& filename);
    bool save(const sview& filename);
    void scaleRects(double factor);
    const header& hdr() const { return _hdr; }
    header& hdr() { return _hdr; }
private:
    header _hdr;
};

}


#endif // IMGR_H
