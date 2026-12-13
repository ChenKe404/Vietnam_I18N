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
#include <filesystem>
#include "font.h"
#include "zip.h"
#include "metadata.h"
#include "common.hpp"
namespace fs = std::filesystem;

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
    bool lock_fps = true;
    bool vsync = false;
    int smaa_level = 0;
    int smaa_type = 2;
    int dxvk_code = 0;  // dxvk状态
    std::string loc = "en-us";
} g_cfg;
extern metadata g_metadata;

using Box = ck::font::Box;

inline bool is_wide_screen() {
    auto v1 = int(((float)g_width / g_height) * 10) / 10.f;
    auto v2 = int((4.0f / 3) * 10) / 10.f;
    return v1 > v2;
}

extern void load_config();

bool query_file(std::string& out, const char* name);

inline const char* tr_ui(const char* src) {
    auto grp = g_text.get("ui");
    return grp ? grp->u8(src) : nullptr;
}

inline bool message_tr(decltype(info) fx, const std::string& text, HWND parent = 0, const std::string& title = "Info") {
    const char* _title = title.c_str(), * _text = text.c_str();
    std::string s_title, s_text;
    auto trs = tr_ui(_title);
    if (trs) {
        u8_to_ansi(trs, s_title);
        _title = s_title.c_str();
    }
    trs = tr_ui(_text);
    if (trs) {
        u8_to_ansi(trs, s_text);
        _text = s_text.c_str();
    }
    return fx(_text, parent, _title);
}

inline bool info_tr(const std::string& text, HWND parent = 0, const std::string& title = "Info") {
    return message_tr(info, text, parent, title);
}

inline bool warning_tr(const std::string& text, HWND parent = 0, const std::string& title = "Warning") {
    return message_tr(warning, text, parent, title);
}

inline bool error_tr(const std::string& text, HWND parent = 0, const std::string& title = "Error") {
    return message_tr(error, text, parent, title);
}

inline bool confirm_tr(const std::string& text, HWND parent = 0, const std::string& title = "Confirm") {
    return message_tr(confirm, text, parent, title);
}


#endif //!PCH_H