#include "dds.h"

#include <algorithm>
#include <cstring>

namespace ck {
namespace {

constexpr int k_block = 4;

u16 read16(const u8 *data)
{
    return static_cast<u16>(data[0] | (data[1] << 8));
}

u32 read32(const u8 *data)
{
    return static_cast<u32>(data[0])
        | (static_cast<u32>(data[1]) << 8)
        | (static_cast<u32>(data[2]) << 16)
        | (static_cast<u32>(data[3]) << 24);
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

struct rgb {
    int r = 0;
    int g = 0;
    int b = 0;
};

rgb from565(u16 value)
{
    return {
        ((value >> 11) & 31) * 255 / 31,
        ((value >> 5) & 63) * 255 / 63,
        (value & 31) * 255 / 31,
    };
}

u16 to565(int r, int g, int b)
{
    return static_cast<u16>(((r * 31 / 255) << 11) | ((g * 63 / 255) << 5) | (b * 31 / 255));
}

int mask_shift(u32 mask)
{
    int shift = 0;
    while (mask && (mask & 1) == 0) {
        mask >>= 1;
        ++shift;
    }
    return shift;
}

void put_pixel(std::vector<u8> *pixels, u32 width, u32 height, int x, int y, int r, int g, int b, int a)
{
    if (x < 0 || y < 0 || static_cast<u32>(x) >= width || static_cast<u32>(y) >= height)
        return;
    u8 *pixel = pixels->data() + (static_cast<usz>(y) * width + x) * 4;
    pixel[0] = static_cast<u8>(r);
    pixel[1] = static_cast<u8>(g);
    pixel[2] = static_cast<u8>(b);
    pixel[3] = static_cast<u8>(a);
}

dds::format fourcc_format(const char fourcc[4])
{
    if (std::memcmp(fourcc, "DXT1", 4) == 0)
        return dds::format::dxt1;
    if (std::memcmp(fourcc, "DXT3", 4) == 0)
        return dds::format::dxt3;
    if (std::memcmp(fourcc, "DXT5", 4) == 0)
        return dds::format::dxt5;
    return dds::format::unknown;
}

const char *format_fourcc(dds::format fmt)
{
    switch (fmt) {
    case dds::format::dxt1: return "DXT1";
    case dds::format::dxt3: return "DXT3";
    case dds::format::dxt5: return "DXT5";
    default: return nullptr;
    }
}

struct block_pixel {
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 0;
};

void sample_block(const u8 *rgba, u32 width, u32 height, int bx, int by, block_pixel *pixels)
{
    for (int py = 0; py < 4; ++py) {
        for (int px = 0; px < 4; ++px) {
            const int x = std::min(bx * 4 + px, static_cast<int>(width) - 1);
            const int y = std::min(by * 4 + py, static_cast<int>(height) - 1);
            const u8 *pixel = rgba + (static_cast<usz>(y) * width + x) * 4;
            pixels[py * 4 + px] = {pixel[0], pixel[1], pixel[2], pixel[3]};
        }
    }
}

void append_color(std::vector<u8> *payload, const block_pixel *pixels, bool allow_punch)
{
    int best = -1;
    int ia = 0;
    int ib = 1;
    for (int i = 0; i < 16; ++i) {
        if (allow_punch && pixels[i].a < 128)
            continue;
        for (int j = i + 1; j < 16; ++j) {
            if (allow_punch && pixels[j].a < 128)
                continue;
            const int dist = (pixels[i].r - pixels[j].r) * (pixels[i].r - pixels[j].r)
                + (pixels[i].g - pixels[j].g) * (pixels[i].g - pixels[j].g)
                + (pixels[i].b - pixels[j].b) * (pixels[i].b - pixels[j].b);
            if (dist > best) {
                best = dist;
                ia = i;
                ib = j;
            }
        }
    }
    u16 c0 = to565(pixels[ia].r, pixels[ia].g, pixels[ia].b);
    u16 c1 = to565(pixels[ib].r, pixels[ib].g, pixels[ib].b);
    if (c0 == c1)
        c1 = c0 == 0 ? 1 : static_cast<u16>(c0 - 1);
    const bool punch = allow_punch && std::any_of(pixels, pixels + 16, [](const block_pixel &pixel) {
        return pixel.a < 128;
    });
    if (punch && c0 > c1)
        std::swap(c0, c1);
    if (!punch && c0 < c1)
        std::swap(c0, c1);
    if (!punch && c0 == c1)
        c0 = std::min<int>(0xFFFF, c0 + 1);

    rgb palette[4] = {from565(c0), from565(c1)};
    if (c0 > c1) {
        palette[2] = {(2 * palette[0].r + palette[1].r) / 3, (2 * palette[0].g + palette[1].g) / 3, (2 * palette[0].b + palette[1].b) / 3};
        palette[3] = {(palette[0].r + 2 * palette[1].r) / 3, (palette[0].g + 2 * palette[1].g) / 3, (palette[0].b + 2 * palette[1].b) / 3};
    } else {
        palette[2] = {(palette[0].r + palette[1].r) / 2, (palette[0].g + palette[1].g) / 2, (palette[0].b + palette[1].b) / 2};
        palette[3] = {};
    }
    u32 bits = 0;
    const int codes = punch ? 3 : 4;
    for (int index = 0; index < 16; ++index) {
        int code = 0;
        if (punch && pixels[index].a < 128) {
            code = 3;
        } else {
            int nearest = 1 << 30;
            for (int n = 0; n < codes; ++n) {
                const int dist = (pixels[index].r - palette[n].r) * (pixels[index].r - palette[n].r)
                    + (pixels[index].g - palette[n].g) * (pixels[index].g - palette[n].g)
                    + (pixels[index].b - palette[n].b) * (pixels[index].b - palette[n].b);
                if (dist < nearest) {
                    nearest = dist;
                    code = n;
                }
            }
        }
        bits |= static_cast<u32>(code) << (2 * index);
    }
    const usz at = payload->size();
    payload->resize(at + 8);
    write16(payload->data() + at, c0);
    write16(payload->data() + at + 2, c1);
    write32(payload->data() + at + 4, bits);
}

void append_dxt3_alpha(std::vector<u8> *payload, const block_pixel *pixels)
{
    u8 alpha[8] = {};
    for (int index = 0; index < 16; ++index) {
        const int nibble = std::min(15, pixels[index].a * 15 / 255);
        alpha[index / 2] = static_cast<u8>(alpha[index / 2] | (nibble << (4 * (index & 1))));
    }
    payload->insert(payload->end(), alpha, alpha + 8);
}

void append_dxt5_alpha(std::vector<u8> *payload, const block_pixel *pixels)
{
    int a0 = 0;
    int a1 = 255;
    for (int index = 0; index < 16; ++index) {
        a0 = std::max(a0, pixels[index].a);
        a1 = std::min(a1, pixels[index].a);
    }
    if (a0 == a1)
        a1 = std::max(0, a0 - 1);
    if (a0 < a1)
        std::swap(a0, a1);
    const int table[8] = {
        a0, a1,
        (6 * a0 + a1) / 7, (5 * a0 + 2 * a1) / 7,
        (4 * a0 + 3 * a1) / 7, (3 * a0 + 4 * a1) / 7,
        (2 * a0 + 5 * a1) / 7, (a0 + 6 * a1) / 7,
    };
    u64 bits = 0;
    for (int index = 0; index < 16; ++index) {
        int code = 0;
        int nearest = 256;
        for (int n = 0; n < 8; ++n) {
            const int dist = std::abs(table[n] - pixels[index].a);
            if (dist < nearest) {
                nearest = dist;
                code = n;
            }
        }
        bits |= static_cast<u64>(code) << (3 * index);
    }
    u8 out[8] = {static_cast<u8>(a0), static_cast<u8>(a1)};
    for (int byte = 0; byte < 6; ++byte)
        out[2 + byte] = static_cast<u8>((bits >> (8 * byte)) & 0xFF);
    payload->insert(payload->end(), out, out + 8);
}

void append_blank(std::vector<u8> *payload, dds::format fmt)
{
    static const u8 color[] = {0x00, 0x00, 0x01, 0x00, 0xff, 0xff, 0xff, 0xff};
    static const u8 dxt5[] = {
        0x00, 0x01, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0x00, 0x00, 0x01, 0x00, 0xff, 0xff, 0xff, 0xff,
    };
    if (fmt == dds::format::dxt1)
        payload->insert(payload->end(), color, color + 8);
    else if (fmt == dds::format::dxt5)
        payload->insert(payload->end(), dxt5, dxt5 + 16);
    else {
        payload->insert(payload->end(), 8, 0);
        payload->insert(payload->end(), color, color + 8);
    }
}

bool decode_level(const u8 *payload, usz payload_size, u32 width, u32 height, const dds::info &info,
                  std::vector<u8> *pixels, usz *consumed, sstr *error)
{
    pixels->assign(static_cast<usz>(width) * height * 4, 0);
    if (info.fmt == dds::format::dxt1 || info.fmt == dds::format::dxt3 || info.fmt == dds::format::dxt5) {
        const int block_size = info.fmt == dds::format::dxt1 ? 8 : 16;
        const int blocks_x = static_cast<int>((width + 3) / 4);
        const int blocks_y = static_cast<int>((height + 3) / 4);
        const usz need = static_cast<usz>(blocks_x) * blocks_y * block_size;
        if (payload_size < need) {
            if (error)
                *error = "DDS 像素数据不足";
            return false;
        }
        usz cursor = 0;
        for (int by = 0; by < blocks_y; ++by) {
            for (int bx = 0; bx < blocks_x; ++bx) {
                const u8 *block = payload + cursor;
                cursor += block_size;
                const u8 *color_block = block + (info.fmt == dds::format::dxt1 ? 0 : 8);
                const u16 c0 = read16(color_block);
                const u16 c1 = read16(color_block + 2);
                const u32 bits = read32(color_block + 4);
                rgb palette[4] = {from565(c0), from565(c1)};
                const bool opaque = c0 > c1 || info.fmt != dds::format::dxt1;
                if (opaque) {
                    palette[2] = {(2 * palette[0].r + palette[1].r) / 3, (2 * palette[0].g + palette[1].g) / 3, (2 * palette[0].b + palette[1].b) / 3};
                    palette[3] = {(palette[0].r + 2 * palette[1].r) / 3, (palette[0].g + 2 * palette[1].g) / 3, (palette[0].b + 2 * palette[1].b) / 3};
                } else {
                    palette[2] = {(palette[0].r + palette[1].r) / 2, (palette[0].g + palette[1].g) / 2, (palette[0].b + palette[1].b) / 2};
                    palette[3] = {};
                }
                int alpha[16];
                std::fill(std::begin(alpha), std::end(alpha), 255);
                if (info.fmt == dds::format::dxt3) {
                    for (int index = 0; index < 16; ++index) {
                        const int nibble = (block[index / 2] >> (4 * (index & 1))) & 0xF;
                        alpha[index] = nibble * 17;
                    }
                } else if (info.fmt == dds::format::dxt5) {
                    const int a0 = block[0];
                    const int a1 = block[1];
                    u64 abits = 0;
                    for (int byte = 0; byte < 6; ++byte)
                        abits |= static_cast<u64>(block[2 + byte]) << (8 * byte);
                    int table[8];
                    if (a0 > a1) {
                        table[0] = a0; table[1] = a1;
                        table[2] = (6 * a0 + a1) / 7; table[3] = (5 * a0 + 2 * a1) / 7;
                        table[4] = (4 * a0 + 3 * a1) / 7; table[5] = (3 * a0 + 4 * a1) / 7;
                        table[6] = (2 * a0 + 5 * a1) / 7; table[7] = (a0 + 6 * a1) / 7;
                    } else {
                        table[0] = a0; table[1] = a1;
                        table[2] = (4 * a0 + a1) / 5; table[3] = (3 * a0 + 2 * a1) / 5;
                        table[4] = (2 * a0 + 3 * a1) / 5; table[5] = (a0 + 4 * a1) / 5;
                        table[6] = 0; table[7] = 255;
                    }
                    for (int index = 0; index < 16; ++index)
                        alpha[index] = table[(abits >> (3 * index)) & 7];
                }
                for (int index = 0; index < 16; ++index) {
                    const int code = (bits >> (2 * index)) & 3;
                    int a = alpha[index];
                    if (!opaque && code == 3)
                        a = 0;
                    put_pixel(pixels, width, height, bx * k_block + (index & 3), by * k_block + (index >> 2),
                              palette[code].r, palette[code].g, palette[code].b, a);
                }
            }
        }
        *consumed = need;
        return true;
    }

    const int channels = static_cast<int>(info.bit_count / 8);
    const usz need = static_cast<usz>(width) * height * channels;
    if (payload_size < need) {
        if (error)
            *error = "DDS 像素数据不足";
        return false;
    }
    const int shifts[4] = {
        mask_shift(info.masks[0]), mask_shift(info.masks[1]),
        mask_shift(info.masks[2]), mask_shift(info.masks[3]),
    };
    for (u32 index = 0; index < width * height; ++index) {
        u32 raw = 0;
        std::memcpy(&raw, payload + index * channels, channels);
        raw = read32(reinterpret_cast<const u8 *>(&raw));
        const int r = info.masks[0] ? (raw & info.masks[0]) >> shifts[0] : 0;
        const int g = info.masks[1] ? (raw & info.masks[1]) >> shifts[1] : 0;
        const int b = info.masks[2] ? (raw & info.masks[2]) >> shifts[2] : 0;
        const int a = info.masks[3] ? (raw & info.masks[3]) >> shifts[3] : 255;
        put_pixel(pixels, width, height, static_cast<int>(index % width), static_cast<int>(index / width), r, g, b, a);
    }
    *consumed = need;
    return true;
}

}

bool dds::is_dds(const u8 *data, usz size)
{
    return size >= 4 && std::memcmp(data, "DDS ", 4) == 0;
}

bool dds::decode(const std::vector<u8> &blob, info *out, std::vector<std::vector<u8>> *bands, sstr *error)
{
    if (!is_dds(blob.data(), blob.size()) || blob.size() < 128) {
        if (error)
            *error = "不是 DDS 纹理";
        return false;
    }
    info parsed;
    parsed.height = read32(blob.data() + 12);
    parsed.width = read32(blob.data() + 16);
    parsed.pitch = read32(blob.data() + 20);
    parsed.mip_count = static_cast<u8>(std::min<u32>(read32(blob.data() + 28), 32));
    parsed.pf_flags = read32(blob.data() + 80);
    std::memcpy(parsed.fourcc, blob.data() + 84, 4);
    parsed.bit_count = read32(blob.data() + 88);
    for (int i = 0; i < 4; ++i)
        parsed.masks[i] = read32(blob.data() + 92 + i * 4);
    parsed.header.assign(blob.begin(), blob.begin() + 128);
    if (parsed.width == 0 || parsed.height == 0 || parsed.width > 16384 || parsed.height > 16384) {
        if (error)
            *error = "DDS 尺寸无效";
        return false;
    }
    if (parsed.pf_flags & 0x4) {
        parsed.fmt = fourcc_format(parsed.fourcc);
        if (parsed.fmt == format::unknown) {
            if (error)
                *error = "不支持的 DDS 格式";
            return false;
        }
    } else if ((parsed.pf_flags & 0x40) && (parsed.bit_count == 24 || parsed.bit_count == 32)) {
        parsed.fmt = format::rgb;
    } else {
        if (error)
            *error = "不支持的 DDS 格式";
        return false;
    }

    const u8 levels = parsed.mip_count == 0 ? 1 : parsed.mip_count;
    const u8 *payload = blob.data() + 128;
    usz left = blob.size() - 128;
    bands->clear();
    u32 width = parsed.width;
    u32 height = parsed.height;
    for (u8 level = 0; level < levels && width && height; ++level) {
        std::vector<u8> pixels;
        usz consumed = 0;
        if (!decode_level(payload, left, width, height, parsed, &pixels, &consumed, error))
            return false;
        bands->push_back(std::move(pixels));
        payload += consumed;
        left -= consumed;
        width = std::max<u32>(1, width / 2);
        height = std::max<u32>(1, height / 2);
        if (level + 1 < levels && (width == 1 && height == 1) && consumed == 0)
            break;
    }
    *out = std::move(parsed);
    return !bands->empty();
}

bool dds::encode(const info &source, const u8 *rgba, u32 width, u32 height, std::vector<u8> *file, sstr *error)
{
    info info = source;
    const char *four = format_fourcc(info.fmt);
    if (!four && info.fmt != format::rgb) {
        info.fmt = fourcc_format(info.fourcc);
        four = format_fourcc(info.fmt);
    }
    if (info.fmt != format::rgb && !four) {
        if (error)
            *error = "不能写回这种 DDS 格式";
        return false;
    }

    u32 out_w = width;
    u32 out_h = height;
    std::vector<u8> padded;
    const u8 *pixels = rgba;
    if (info.fmt != format::rgb) {
        out_w = std::max<u32>(4, (width + 3) & ~3u);
        out_h = std::max<u32>(4, (height + 3) & ~3u);
        if (out_w != width || out_h != height) {
            padded.assign(static_cast<usz>(out_w) * out_h * 4, 0);
            for (u32 y = 0; y < height; ++y)
                std::memcpy(padded.data() + static_cast<usz>(y) * out_w * 4, rgba + static_cast<usz>(y) * width * 4, static_cast<usz>(width) * 4);
            pixels = padded.data();
        }
    }

    std::vector<u8> payload;
    if (info.fmt != format::rgb) {
        const int blocks_x = static_cast<int>(out_w / 4);
        const int blocks_y = static_cast<int>(out_h / 4);
        for (int by = 0; by < blocks_y; ++by) {
            for (int bx = 0; bx < blocks_x; ++bx) {
                block_pixel block[16];
                sample_block(pixels, out_w, out_h, bx, by, block);
                const bool blank = std::all_of(block, block + 16, [](const block_pixel &pixel) {
                    return pixel.a < 8;
                });
                if (blank) {
                    append_blank(&payload, info.fmt);
                    continue;
                }
                if (info.fmt == format::dxt1) {
                    append_color(&payload, block, true);
                } else if (info.fmt == format::dxt3) {
                    append_dxt3_alpha(&payload, block);
                    append_color(&payload, block, false);
                } else {
                    append_dxt5_alpha(&payload, block);
                    append_color(&payload, block, false);
                }
            }
        }
    } else {
        const int channels = static_cast<int>(info.bit_count / 8);
        if (channels != 3 && channels != 4) {
            if (error)
                *error = "不能写回这种 DDS 格式";
            return false;
        }
        const int shifts[4] = {
            mask_shift(info.masks[0]), mask_shift(info.masks[1]),
            mask_shift(info.masks[2]), mask_shift(info.masks[3]),
        };
        payload.resize(static_cast<usz>(out_w) * out_h * channels);
        usz cursor = 0;
        for (u32 y = 0; y < out_h; ++y) {
            for (u32 x = 0; x < out_w; ++x) {
                const u8 *pixel = pixels + (static_cast<usz>(y) * out_w + x) * 4;
                u32 raw = (static_cast<u32>(pixel[0]) << shifts[0])
                    | (static_cast<u32>(pixel[1]) << shifts[1])
                    | (static_cast<u32>(pixel[2]) << shifts[2]);
                if (info.masks[3])
                    raw |= static_cast<u32>(pixel[3]) << shifts[3];
                u8 encoded[4];
                write32(encoded, raw);
                std::memcpy(payload.data() + cursor, encoded, channels);
                cursor += channels;
            }
        }
    }

    std::vector<u8> header = info.header;
    if (header.size() < 128) {
        header.assign(128, 0);
        std::memcpy(header.data(), "DDS ", 4);
        write32(header.data() + 4, 124);
    }
    write32(header.data() + 12, out_h);
    write32(header.data() + 16, out_w);
    write32(header.data() + 28, 0);
    if (four)
        std::memcpy(header.data() + 84, four, 4);
    file->clear();
    file->insert(file->end(), header.begin(), header.end());
    file->insert(file->end(), payload.begin(), payload.end());
    return true;
}

}
