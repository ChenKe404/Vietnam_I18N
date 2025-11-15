#ifndef CK_COMMON_HPP
#define CK_COMMON_HPP

#include <string>
#define NOMINMAX
#include <windows.h>

template<typename T>
inline void fix_in_range(T& v, T min, T max) {
    if (v < min) v = min;
    if (v > max) v = max;
}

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

inline bool info(const std::string& text, HWND parent = 0, const std::string& title = "Info") {
    return MessageBoxA(parent, text.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION) == IDOK;
}

inline bool warning(const std::string& text, HWND parent = 0, const std::string& title = "Warning") {
    return MessageBoxA(parent, text.c_str(), title.c_str(), MB_OK | MB_ICONWARNING) == IDOK;
}

inline bool error(const std::string& text, HWND parent = 0, const std::string& title = "Error") {
    return MessageBoxA(parent, text.c_str(), title.c_str(), MB_OK | MB_ICONERROR) == IDOK;
}

inline bool confirm(const std::string& text, HWND parent = 0, const std::string& title = "Confirm") {
    return MessageBoxA(parent, text.c_str(), title.c_str(), MB_YESNO | MB_ICONQUESTION) == IDYES;
}

// 当前系统区域
inline std::string system_local() {
    char buf[256];
    auto lcid = GetUserDefaultLCID();
    GetLocaleInfoA(lcid, LOCALE_SNAME, buf, 256);
    return buf;
}

inline std::wstring local_desc(LCID lcid) {
    std::wstring desc;
    if (lcid == 0)
        return desc;
    wchar_t buf[256];
    auto ret = GetLocaleInfoW(lcid, LOCALE_SNATIVELANGNAME, buf, 256);
    if (ret > 0) desc.append(buf);
    ret = GetLocaleInfoW(lcid, LOCALE_SNATIVECTRYNAME, buf, 256);
    if (ret > 0) desc.append(L" - ").append(buf);
    return desc;
}

// 获取区域描述
inline std::wstring local_desc(const wchar_t* loc) {
    return local_desc(LocaleNameToLCID(loc, 0));
}

inline int multi_to_wide(const char* multi, std::wstring& wide, UINT CP = GetACP()) {
	int sz = MultiByteToWideChar(CP, 0, multi, -1, nullptr, 0);
	if (sz < 1) return 0;
	wide.resize(sz);
	auto ret = MultiByteToWideChar(CP, 0, multi, -1, wide.data(), sz);
	if (ret > 0) wide.resize(sz - 1);   // 输出不包括nul结尾
	return ret;
}

inline int wide_to_multi(const wchar_t* wide, std::string& multi, UINT CP = GetACP()) {
	auto sz = WideCharToMultiByte(CP, 0, wide, -1, nullptr, 0, 0, 0);
	if (sz < 1) return 0;
	multi.resize(sz);
	auto ret = WideCharToMultiByte(CP, 0, wide, -1, multi.data(), sz, 0, 0);
	if (ret > 0) multi.resize(sz - 1);   // 输出不包括nul结尾
	return ret;
}

inline int u8_to_wide(const char* u8str, std::wstring& out) {
	return multi_to_wide(u8str, out, CP_UTF8);
}

inline int wide_to_u8(const wchar_t* wide, std::string& out) {
	return wide_to_multi(wide, out, CP_UTF8);
}

inline int u8_to_ansi(const char* u8, std::string& out) {
    std::wstring wstr;
    u8_to_wide(u8, wstr);
    return wide_to_multi(wstr.c_str(), out, GetACP());
}

inline int ansi_to_u8(const char* ansi, std::string& out) {
    std::wstring wstr;
    u8_to_wide(ansi, wstr);
    return wide_to_multi(wstr.c_str(), out, CP_UTF8);
}

// 枚举目录子项
inline std::vector<std::string> enum_children(
    const std::string& dir,
    int which  // 0: 文件 1:目录 2:文件和目录
) {
    WIN32_FIND_DATAA fd;
    HANDLE hFind = ::FindFirstFileA((dir + "/*").c_str(), &fd);

    std::vector<std::string> ret;
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do {
            if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
                continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (which > 0)
                    ret.push_back(fd.cFileName);
            }
            else if (which != 1)
                ret.push_back(fd.cFileName);
        } while (::FindNextFileA(hFind, &fd));

        ::FindClose(hFind);
    }
    return ret;
}

#endif // CK_COMMON_HPP