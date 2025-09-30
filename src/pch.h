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

extern bool g_windowed;
extern int g_width;
extern int g_height;

constexpr auto REG_SETTINGS = "SOFTWARE\\Sci Games\\Conflict Vietnam\\Device Settings";

#endif //!PCH_H