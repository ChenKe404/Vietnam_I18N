#include "imgr.h"
#include <fstream>
#include <cstring>
#include <limits>
#include <algorithm>
#include <cmath>
#include <bio.hpp>

namespace imgr {
using namespace ck;

void file::scaleRects(double factor)
{
    const auto scale = [factor](u16 value, long minimum) {
        return static_cast<u16>(std::clamp(std::lround(value * factor), minimum, 65535L));
    };
    for (auto &sprite : *this) {
        sprite.rc.x = scale(sprite.rc.x, 0);
        sprite.rc.y = scale(sprite.rc.y, 0);
        sprite.rc.w = scale(sprite.rc.w, 1);
        sprite.rc.h = scale(sprite.rc.h, 1);
    }
}

// 字节结构, 文件头和精灵结构都有不定长字符串, 所以他们都是不定长的
// 文件头: imgr(4) + version(1) + version(1) + flags(1) + count(4) + len_of_image_name(1) + image_name(?)
// 精灵: len_of_name(1) + name(?) + show_size(4) + rect(8)
// 初版 load 在判断 version 之后又读了一次 version，save 按同样的字节写出。

bool file::load(const sview &filename)
{
    std::ifstream fi(sstr(filename), std::ios::binary);
    if(!fi) return false;
    bio::reader<bio::Stream> rd(fi);
    clear();
    char tag[4];
    auto sz = rd.read(tag, 4);
    if(sz < 4 || std::memcmp(tag,"imgr",4) != 0)
        return false;
    if(rd.read(&_hdr.version) < 1)
        return false;

    // 初版
    if(_hdr.version == 0) {
        if(rd.read(&_hdr.version) < 1)
            return false;
        if(rd.read(&_hdr.flags) < 1)
            return false;
        if(rd.read(&_hdr.count) < 4)
            return false;
        u8 len = 0;
        if(rd.read(&len) < 1)
            return false;
        _hdr.image.resize(len);
        if(rd.read(_hdr.image.data(), len) < len)
            return false;

        for(u32 i=0;i<_hdr.count;++i) {
            sprite spr;
            if(rd.read(&len) < 1)
                return false;
            spr.name.resize(len);
            if(rd.read(spr.name.data(), len) < len)
                return false;
            if(rd.read(&spr.show.w) < 2)
                return false;
            if(rd.read(&spr.show.h) < 2)
                return false;
            if(rd.read(&spr.rc.x) < 2)
                return false;
            if(rd.read(&spr.rc.y) < 2)
                return false;
            if(rd.read(&spr.rc.w) < 2)
                return false;
            if(rd.read(&spr.rc.h) < 2)
                return false;
            push_back(std::move(spr));
        }
        return true;
    }
    return false;
}

bool file::save(const sview &filename)
{
    if(_hdr.version != 0 || _hdr.image.size() > 255 ||
        size() > std::numeric_limits<u32>::max()) {
        return false;
    }
    for(const auto &spr : *this) {
        if(spr.name.size() > 255)
            return false;
    }

    std::ofstream fo(sstr(filename), std::ios::binary);
    if(!fo) return false;
    _hdr.count = size();
    bio::writer<bio::Stream> wt(fo);
    wt.write("imgr",4);
    wt.write(&_hdr.version,1);
    if(_hdr.version == 0) {
        wt.write(&_hdr.version, 1);
        wt.write(&_hdr.flags, 1);
        wt.write(&_hdr.count, 4);
        u8 len = u8(_hdr.image.size());
        wt.write(&len,1);
        wt.write(_hdr.image.data(), len);
        for(const auto &spr : *this) {
            len = u8(spr.name.size());
            wt.write(&len, 1);
            wt.write(spr.name.data(), len);
            wt.write(&spr.show.w,2);
            wt.write(&spr.show.h,2);
            wt.write(&spr.rc.x,2);
            wt.write(&spr.rc.y,2);
            wt.write(&spr.rc.w,2);
            wt.write(&spr.rc.h,2);
        }
    }
    fo.flush();
    return fo.good();
}

}
