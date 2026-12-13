#ifndef COMMON_DDS_H
#define COMMON_DDS_H

#include "types.h"

#include <vector>

namespace ck {

class dds
{
public:
    enum class format {
        unknown,
        dxt1,
        dxt3,
        dxt5,
        rgb,
    };

    struct info {
        u32 width = 0;
        u32 height = 0;
        u32 pitch = 0;
        u32 pf_flags = 0;
        char fourcc[4] = {};
        u32 bit_count = 0;
        u32 masks[4] = {};
        u8 mip_count = 0;
        format fmt = format::unknown;
        std::vector<u8> header;
    };

    static bool is_dds(const u8 *data, usz size);
    static bool decode(const std::vector<u8> &blob, info *out, std::vector<std::vector<u8>> *bands, sstr *error);
    static bool encode(const info &source, const u8 *rgba, u32 width, u32 height, std::vector<u8> *file, sstr *error);
};

}

#endif
