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
#include <unordered_map>
#include <mutex>
#include "font.h"
#include <cktext/text.h>

extern std::string g_module_dir;    // 麦模块目录
extern std::string g_res_dir;       // 资源目录
extern std::string g_loc_dir;       // 本地语言资源目录
extern bool g_windowed;
extern int g_width;
extern int g_height;
extern CFont g_font_s;
extern CFont g_font_m;
extern CFont g_font_l;
extern CFontDrawer g_font_dwr;
extern ck::Text g_text;

using Box = ck::FontDrawer::Box;

constexpr auto REG_SETTINGS = "SOFTWARE\\Sci Games\\Conflict Vietnam\\Device Settings";

inline bool equal(const char* a, const char* b) {
    return strcmp(a, b) == 0;
}

inline bool equal(const wchar_t* a, const wchar_t* b) {
    return lstrcmpW(a, b) == 0;
}

inline bool equalnc(const char* a, const char* b) {
    return _stricmp(a, b) == 0;
}

int u8_to_wide(const char* u8str, std::wstring& out);

int wide_to_u8(const wchar_t* wide, std::string& out);

#endif //!PCH_H