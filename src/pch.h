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

extern std::string g_module_dir;    // 麦模块目录
extern std::string g_res_dir;       // 资源目录
extern std::string g_loc_dir;       // 本地语言资源目录
extern bool g_windowed;
extern int g_width;
extern int g_height;
extern CFont g_font_s;
extern CFont g_font_m;
extern CFont g_font_l;
extern CFont g_font_sub;
extern CFontDrawer g_font_dwr;
extern ck::Text g_text;
extern ck::zipo g_zip_loc;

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

template<class C>
inline void trim(std::basic_string<C>& s) {
    while (!s.empty() && s.back() == ' ')
        s.pop_back();
    while (!s.empty() && s.front() == ' ')
        s.erase(0, 1);
}

inline bool is_wide_screen() {
    auto v1 = int(((float)g_width / g_height) * 10) / 10.f;
    auto v2 = int((4.0f / 3) * 10) / 10.f;
    return v1 > v2;
}

int multi2wide(const char* multi, std::wstring& wide, UINT CP);

int wide2multi(const wchar_t* wide, std::string& multi, UINT CP);

int u8_to_wide(const char* u8str, std::wstring& out);

int wide_to_u8(const wchar_t* wide, std::string& out);

#endif //!PCH_H