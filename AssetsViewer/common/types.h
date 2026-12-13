#ifndef TYPES_H
#define TYPES_H

#include <cstdint>
#include <string>
#include <string_view>
#include <filesystem>
namespace fs = std::filesystem;

using i8 = int8_t;
using u8 = uint8_t;
using i16 = int16_t;
using u16 = uint16_t;
using i32 = int32_t;
using u32 = uint32_t;
using i64 = int64_t;
using u64 = uint64_t;
using f32 = float;
using f64 = double;
using usz = size_t;
using isz = intptr_t;
using cstr = const char*;
using sstr = std::string;
using sview = std::string_view;

struct argb {
    argb(u32 hex) : v{u8(hex>>24),u8(hex>>16),u8(hex>>8),u8(hex)} {}
    argb(u8 r, u8 g, u8 b, u8 a = 0xff) : v{a,r,g,b} {}
    u8 a() const { return v[0]; }
    u8 r() const { return v[1]; }
    u8 g() const { return v[2]; }
    u8 b() const { return v[3]; }
    u8& a() { return v[0]; }
    u8& r() { return v[1]; }
    u8& g() { return v[2]; }
    u8& b() { return v[3]; }
    f32 fa() const { return v[0] / 255.0f; }
    f32 fr() const { return v[1] / 255.0f; }
    f32 fg() const { return v[2] / 255.0f; }
    f32 fb() const { return v[3] / 255.0f; }
    operator u32() const {
        return (v[0]<<24) | (v[1]<<16) | (v[2]<<8) | v[3];
    }
private:
    u8 v[4];
};

template<typename T>
struct box {
    T x=0,y=0,w=0,h=0;
};

template<typename T>
struct vec2 {
    union {
        T x=0,u,w;
    };
    union {
        T y=0,v,h;
    };
};
using vec2f = vec2<f32>;
using vec2d = vec2<f64>;
using vec2i = vec2<i32>;

template<typename T>
struct vec3 {
    union {
        T x=0,r;
    };
    union {
        T y=0,g;
    };
    union {
        T z=0,b;
    };
};
using vec3f = vec3<f32>;
using vec3d = vec3<f64>;
using vec3i = vec3<i32>;

#endif // TYPES_H
