#include "image.h"
#include "dds.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "../3rd/stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "../3rd/stb_image_write.h"

namespace ck {
namespace {

sstr extension_of(sview path)
{
    const auto slash = path.find_last_of("/\\");
    const auto dot = path.find_last_of('.');
    if (dot == sview::npos || (slash != sview::npos && dot < slash))
        return {};
    sstr ext(path.substr(dot + 1));
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return ext;
}

bool read_file(sview path, std::vector<u8> *bytes, sstr *error)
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
            *error = "无法读取 " + sstr(path);
        return false;
    }
    return true;
}

bool write_file(sview path, const u8 *data, usz size, sstr *error)
{
    std::ofstream file(fs::u8path(path), std::ios::binary);
    if (!file) {
        if (error)
            *error = "无法写入 " + sstr(path);
        return false;
    }
    if (size)
        file.write(reinterpret_cast<const char *>(data), static_cast<std::streamsize>(size));
    if (!file) {
        if (error)
            *error = "无法写入 " + sstr(path);
        return false;
    }
    return true;
}

void stb_write(void *context, void *data, int size)
{
    auto *bytes = static_cast<std::vector<u8> *>(context);
    const auto *src = static_cast<const u8 *>(data);
    bytes->insert(bytes->end(), src, src + size);
}

image::FORMAT format_from_ext(const sstr &ext)
{
    if (ext == "dds")
        return image::DXT3;
    if (ext == "bmp")
        return image::BMP;
    if (ext == "tga")
        return image::TGA;
    if (ext == "jpg" || ext == "jpeg")
        return image::JPEG;
    return image::PNG;
}

image::FORMAT format_from_dds(dds::format fmt)
{
    switch (fmt) {
    case dds::format::dxt1: return image::DXT1;
    case dds::format::dxt5: return image::DXT5;
    case dds::format::dxt3: return image::DXT3;
    default: return image::PNG;
    }
}

dds::format dds_from_props(image::FORMAT format)
{
    switch (format) {
    case image::DXT1: return dds::format::dxt1;
    case image::DXT5: return dds::format::dxt5;
    case image::DXT3: return dds::format::dxt3;
    default: return dds::format::unknown;
    }
}

}

bool image::load(const sview &file)
{
    clear();
    std::vector<u8> blob;
    if (!read_file(file, &blob, &_error))
        return false;
    if (dds::is_dds(blob.data(), blob.size())) {
        dds::info info;
        if (!dds::decode(blob, &info, &_bands, &_error))
            return false;
        _width = info.width;
        _height = info.height;
        _level_width.clear();
        _level_height.clear();
        u32 level_w = info.width;
        u32 level_h = info.height;
        for (usz i = 0; i < _bands.size(); ++i) {
            _level_width.push_back(level_w);
            _level_height.push_back(level_h);
            level_w = std::max<u32>(1, level_w / 2);
            level_h = std::max<u32>(1, level_h / 2);
        }
        _props.format = format_from_dds(info.fmt);
        _props.alpha = true;
        _props.count_mipmap = static_cast<u8>(_bands.size());
        _dds_header = std::move(info.header);
        _pf_flags = info.pf_flags;
        std::memcpy(_fourcc, info.fourcc, 4);
        _bit_count = info.bit_count;
        std::memcpy(_masks, info.masks, sizeof(_masks));
        _mip = 0;
        return valid();
    }

    int width = 0;
    int height = 0;
    int components = 0;
    unsigned char *pixels = stbi_load_from_memory(
        blob.data(), static_cast<int>(blob.size()), &width, &height, &components, 4);
    if (!pixels) {
        _error = stbi_failure_reason() ? stbi_failure_reason() : "无法解码图片";
        return false;
    }
    resize_band(static_cast<u32>(width), static_cast<u32>(height));
    _level_width = {_width};
    _level_height = {_height};
    std::memcpy(_bands[0].data(), pixels, static_cast<usz>(width) * height * 4);
    stbi_image_free(pixels);
    _props.format = format_from_ext(extension_of(file));
    _props.alpha = components == 4 || _props.format == PNG || _props.format == TGA;
    _props.count_mipmap = 0;
    return valid();
}

bool image::save(const sview &file, const image::props &save_props)
{
    if (!valid()) {
        _error = "没有可保存的图像";
        return false;
    }
    const sstr ext = extension_of(file);
    if (ext == "dds" || save_props.format == DXT1 || save_props.format == DXT3 || save_props.format == DXT5) {
        if (ext != "dds" && (save_props.format == DXT1 || save_props.format == DXT3 || save_props.format == DXT5)) {
            _error = "压缩格式只能写入 dds";
            return false;
        }
        dds::info info;
        info.header = _dds_header;
        info.pf_flags = _pf_flags;
        std::memcpy(info.fourcc, _fourcc, 4);
        info.bit_count = _bit_count ? _bit_count : 32;
        std::memcpy(info.masks, _masks, sizeof(info.masks));
        info.fmt = dds_from_props(save_props.format);
        if (ext == "dds" && info.fmt == dds::format::unknown && (_pf_flags & 0x4)) {
            if (std::memcmp(_fourcc, "DXT1", 4) == 0)
                info.fmt = dds::format::dxt1;
            else if (std::memcmp(_fourcc, "DXT5", 4) == 0)
                info.fmt = dds::format::dxt5;
            else
                info.fmt = dds::format::dxt3;
        }
        if (ext == "dds" && info.fmt == dds::format::unknown) {
            info.fmt = dds::format::rgb;
            if (!info.bit_count)
                info.bit_count = 32;
            if (!info.masks[0]) {
                info.masks[0] = 0x000000FF;
                info.masks[1] = 0x0000FF00;
                info.masks[2] = 0x00FF0000;
                info.masks[3] = 0xFF000000;
                info.pf_flags = 0x41;
            }
        }
        std::vector<u8> bytes;
        if (!dds::encode(info, band().data(), _width, _height, &bytes, &_error))
            return false;
        return write_file(file, bytes.data(), bytes.size(), &_error);
    }

    std::vector<u8> bytes;
    int ok = 0;
    const data &pixels = band();
    if (ext == "png" || save_props.format == PNG)
        ok = stbi_write_png_to_func(stb_write, &bytes, static_cast<int>(_width), static_cast<int>(_height), 4, pixels.data(), static_cast<int>(_width) * 4);
    else if (ext == "bmp" || save_props.format == BMP)
        ok = stbi_write_bmp_to_func(stb_write, &bytes, static_cast<int>(_width), static_cast<int>(_height), 4, pixels.data());
    else if (ext == "tga" || save_props.format == TGA)
        ok = stbi_write_tga_to_func(stb_write, &bytes, static_cast<int>(_width), static_cast<int>(_height), 4, pixels.data());
    else if (ext == "jpg" || ext == "jpeg" || save_props.format == JPEG)
        ok = stbi_write_jpg_to_func(stb_write, &bytes, static_cast<int>(_width), static_cast<int>(_height), 4, pixels.data(), 95);
    else {
        _error = "不能写回这种图片格式";
        return false;
    }
    if (!ok) {
        _error = "图片编码失败";
        return false;
    }
    return write_file(file, bytes.data(), bytes.size(), &_error);
}

void image::clear()
{
    _bands.clear();
    _level_width.clear();
    _level_height.clear();
    _width = 0;
    _height = 0;
    _mip = 0;
    _error.clear();
    _dds_header.clear();
    _pf_flags = 0;
    _bit_count = 0;
    std::memset(_fourcc, 0, sizeof(_fourcc));
    std::memset(_masks, 0, sizeof(_masks));
    _props = {};
}

bool image::valid() const
{
    return !_bands.empty() && _mip < _bands.size() && _mip < _level_width.size()
        && _level_width[_mip] > 0 && _level_height[_mip] > 0
        && _bands[_mip].size() >= static_cast<usz>(_level_width[_mip]) * _level_height[_mip] * 4;
}

const image::props &image::get_props() const
{
    return _props;
}

u32 image::width() const
{
    return _mip < _level_width.size() ? _level_width[_mip] : _width;
}

u32 image::height() const
{
    return _mip < _level_height.size() ? _level_height[_mip] : _height;
}

const sstr &image::error() const
{
    return _error;
}

u32 image::read(std::function<void(const argb &, u16 x, u16 y)> cb, const box<u16> &area) const
{
    if (!valid() || !cb)
        return 0;
    const u32 x0 = area.w == 0 && area.h == 0 ? 0 : area.x;
    const u32 y0 = area.w == 0 && area.h == 0 ? 0 : area.y;
    const u32 view_w = width();
    const u32 view_h = height();
    const u32 w = area.w == 0 && area.h == 0 ? view_w : area.w;
    const u32 h = area.w == 0 && area.h == 0 ? view_h : area.h;
    u32 count = 0;
    const data &pixels = band();
    for (u32 y = 0; y < h; ++y) {
        if (y0 + y >= view_h)
            break;
        for (u32 x = 0; x < w; ++x) {
            if (x0 + x >= view_w)
                break;
            const u8 *pixel = pixels.data() + (static_cast<usz>(y0 + y) * view_w + (x0 + x)) * 4;
            cb(argb(pixel[0], pixel[1], pixel[2], pixel[3]), static_cast<u16>(x0 + x), static_cast<u16>(y0 + y));
            ++count;
        }
    }
    return count;
}

u32 image::write(std::function<bool(argb &, u16 x, u16 y)> cb, const box<u16> &area)
{
    if (!valid() || !cb)
        return 0;
    const u32 x0 = area.w == 0 && area.h == 0 ? 0 : area.x;
    const u32 y0 = area.w == 0 && area.h == 0 ? 0 : area.y;
    const u32 view_w = width();
    const u32 view_h = height();
    const u32 w = area.w == 0 && area.h == 0 ? view_w : area.w;
    const u32 h = area.w == 0 && area.h == 0 ? view_h : area.h;
    u32 count = 0;
    data &pixels = band();
    for (u32 y = 0; y < h; ++y) {
        if (y0 + y >= view_h)
            break;
        for (u32 x = 0; x < w; ++x) {
            if (x0 + x >= view_w)
                break;
            u8 *pixel = pixels.data() + (static_cast<usz>(y0 + y) * view_w + (x0 + x)) * 4;
            argb color(pixel[0], pixel[1], pixel[2], pixel[3]);
            if (!cb(color, static_cast<u16>(x0 + x), static_cast<u16>(y0 + y)))
                continue;
            pixel[0] = color.r();
            pixel[1] = color.g();
            pixel[2] = color.b();
            pixel[3] = color.a();
            ++count;
        }
    }
    return count;
}

image &image::scale(float ratio)
{
    image scaled_image = scaled(ratio);
    if (scaled_image.valid())
        *this = std::move(scaled_image);
    return *this;
}

image image::scaled(float ratio) const
{
    image out;
    if (!valid() || ratio <= 0.f) {
        out._error = "无法缩放图像";
        return out;
    }
    const u32 width = std::max<u32>(1, static_cast<u32>(std::lround(_width * ratio)));
    const u32 height = std::max<u32>(1, static_cast<u32>(std::lround(_height * ratio)));
    out.resize_band(width, height);
    out._level_width = {width};
    out._level_height = {height};
    out._props = _props;
    out._props.count_mipmap = _props.format == DXT1 || _props.format == DXT3 || _props.format == DXT5 ? 1 : 0;
    out._pf_flags = _pf_flags;
    std::memcpy(out._fourcc, _fourcc, 4);
    out._bit_count = _bit_count;
    std::memcpy(out._masks, _masks, sizeof(_masks));
    out._dds_header = _dds_header;
    const data &src = band();
    data &dst = out._bands[0];
    for (u32 y = 0; y < height; ++y) {
        const f64 src_y = (static_cast<f64>(y) + 0.5) * _height / height - 0.5;
        const int y0 = std::clamp(static_cast<int>(std::floor(src_y)), 0, static_cast<int>(_height) - 1);
        const int y1 = std::min(y0 + 1, static_cast<int>(_height) - 1);
        const f64 fy = src_y - y0;
        for (u32 x = 0; x < width; ++x) {
            const f64 src_x = (static_cast<f64>(x) + 0.5) * _width / width - 0.5;
            const int x0 = std::clamp(static_cast<int>(std::floor(src_x)), 0, static_cast<int>(_width) - 1);
            const int x1 = std::min(x0 + 1, static_cast<int>(_width) - 1);
            const f64 fx = src_x - x0;
            u8 *pixel = dst.data() + (static_cast<usz>(y) * width + x) * 4;
            for (int channel = 0; channel < 4; ++channel) {
                const f64 top = src[(static_cast<usz>(y0) * _width + x0) * 4 + channel] * (1.0 - fx)
                    + src[(static_cast<usz>(y0) * _width + x1) * 4 + channel] * fx;
                const f64 bottom = src[(static_cast<usz>(y1) * _width + x0) * 4 + channel] * (1.0 - fx)
                    + src[(static_cast<usz>(y1) * _width + x1) * 4 + channel] * fx;
                pixel[channel] = static_cast<u8>(std::clamp(std::lround(top * (1.0 - fy) + bottom * fy), 0L, 255L));
            }
        }
    }
    return out;
}

bool image::select_mipmap(u8 idx)
{
    if (idx >= _bands.size())
        return false;
    _mip = idx;
    return true;
}

void image::resize_band(u32 width, u32 height)
{
    _width = width;
    _height = height;
    _bands.assign(1, data(static_cast<usz>(width) * height * 4, 0));
    _level_width = {width};
    _level_height = {height};
    _mip = 0;
}

image::data &image::band()
{
    return _bands[_mip];
}

const image::data &image::band() const
{
    return _bands[_mip];
}

}
