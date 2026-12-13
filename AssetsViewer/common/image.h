#ifndef COMMON_IMAGE_H
#define COMMON_IMAGE_H

#include "types.h"

#include <functional>
#include <vector>

namespace ck {

class image {
public:
    enum FORMAT {
        DXT1,
        DXT3,
        DXT5,
        BMP,
        PNG,
        TGA,
        JPEG,
    };
    struct props {
        FORMAT format = PNG;
        bool alpha = true;
        u8 count_mipmap = 0;    // 仅对DDS有效
    };
public:
    // 加载图像
    bool load(const sview &file);
    // 保存图像
    bool save(const sview &file, const props &save_props);
    // 清空图像数据
    void clear();
    // 图像是否有效
    bool valid() const;
    // 图像属性
    const props &get_props() const;
    u32 width() const;
    u32 height() const;
    const sstr &error() const;

    // 读取像素
    // @param cb 像素回调, 按行扫描; 调用次数为box的w*h
    // @param box 指定读取的矩形位置, 宽高为空则全部读取
    // @return 已读取的像素个数
    u32 read(std::function<void(const argb &, u16 x, u16 y)> cb, const box<u16> &box = {}) const;
    // 写入像素
    // @param cb 像素回调, 按行扫描; 调用次数为box的w*h, 返回false则忽略此像素
    // @param box 指定写入的矩形位置, 宽高为空则写入全部
    // @return 已写入的像素个数
    u32 write(std::function<bool(argb &, u16 x, u16 y)> cb, const box<u16> &box = {});

    // 缩放本身
    image &scale(float ratio);
    // 创建缩放后的新图
    image scaled(float ratio) const;
    // 选择当前DDS的mipmap层, 仅对DDS有效
    bool select_mipmap(u8 idx);

private:
    // 如果DDS有mipmap则_bands.size > 1
    // 普通图像则_bands.size == 1
    using data = std::vector<u8>;
    void resize_band(u32 width, u32 height);
    data &band();
    const data &band() const;

    struct props _props;
    sstr _error;
    u32 _width = 0;
    u32 _height = 0;
    u8 _mip = 0;
    std::vector<u32> _level_width;
    std::vector<u32> _level_height;
    std::vector<data> _bands;
    std::vector<u8> _dds_header;
    u32 _pf_flags = 0;
    char _fourcc[4] = {};
    u32 _bit_count = 0;
    u32 _masks[4] = {};
};

}

#endif
