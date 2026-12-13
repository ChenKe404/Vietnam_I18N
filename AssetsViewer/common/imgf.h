#ifndef COMMON_IMGF_H
#define COMMON_IMGF_H

#include <cstdint>
#include <string>
#include <vector>
#include "types.h"

namespace imgf {

struct sprite
{
    int index = 0;
    sstr name;
    u16 x = 0;
    u16 y = 0;
    u16 w = 0;
    u16 h = 0;
    std::vector<u8> record;

    void writeRect();
};

struct file
{
    bool load(const sview &filePath, sstr *error);
    bool save(const sview &filePath, sstr *error) const;
    void scaleRects(double factor);
    std::vector<u8> toBytes() const;

    sstr path;
    u16 version = 0;
    u16 color_bits = 0;
    u16 flags = 0;
    sstr page_name;
    std::vector<u8> header;
    std::vector<sprite> sprites;
};

}

#endif
