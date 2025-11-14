#ifndef PCH_H
#define PCH_H

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <stdio.h>
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <algorithm>
#include <cktext/text.h>
#include "font.h"
#include "zip.h"
#include "common.hpp"

extern std::string g_module_dir;    // 麦模块目录
extern std::string g_res_dir;       // 资源目录
extern std::string g_loc_dir;       // 本地语言资源目录
extern int g_width;
extern int g_height;
extern CFont g_font_s;
extern CFont g_font_m;
extern CFont g_font_l;
extern CFont g_font_sub;
extern CFontDrawer g_font_dwr;
extern ck::Text g_text;
extern ck::zipo g_zip_loc;
extern HINSTANCE g_hInstance;
extern bool g_english;
extern struct {
    bool windowed = false;
    bool sub_movie = true; // 过场动画字幕
    bool sub_audio = true; // 语音字幕
    bool dxvk = false;
    int msaa = 0;
    std::string loc = "en-ue";
} g_cfg;

using Box = ck::FontDrawer::Box;

inline bool is_wide_screen() {
    auto v1 = int(((float)g_width / g_height) * 10) / 10.f;
    auto v2 = int((4.0f / 3) * 10) / 10.f;
    return v1 > v2;
}

extern void load_config();

#endif //!PCH_H