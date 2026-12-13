#include <time.h>
#include <algorithm>
#include <minidumpapiset.h>
#include <game/Reg.h>
#include "pch.h"
#pragma comment(lib, "dbghelp.lib")

extern "C" {
    __declspec(dllexport) void vietnam() {}
}

std::string g_module_dir;
std::string g_res_dir;
std::string g_loc_dir;
int g_width = 800;
int g_height = 600;
ck::zipo g_zip;
ck::zipo g_zip_loc;
bool g_english = true;
HINSTANCE g_hInstance;

decltype(g_cfg) g_cfg;
metadata g_metadata;

static LONG WINAPI _UnhandledExceptionFilter_(PEXCEPTION_POINTERS pExceptionInfo)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_s(&tm, &t);

    char name[MAX_PATH];
    sprintf(name, "dump_i18n_%04d%02d%02d_%02d%02d%02d.dmp",
        tm.tm_year + 1900,
        tm.tm_mon + 1,
        tm.tm_mday,
        tm.tm_hour,
        tm.tm_min,
        tm.tm_sec
    );

    //auto path = g_module_dir + "/dump/";
    //if (!CreateDirectoryA(path.c_str(), NULL))
    //    return EXCEPTION_EXECUTE_HANDLER;
    //path.append(name);
    //HANDLE hFile = CreateFileA(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    //if (hFile != INVALID_HANDLE_VALUE)
    //{
    //    MINIDUMP_EXCEPTION_INFORMATION mdei{ 0 };
    //    mdei.ThreadId = GetCurrentThreadId();
    //    mdei.ExceptionPointers = pExceptionInfo;
    //    mdei.ClientPointers = FALSE;

    //    MINIDUMP_TYPE type = MINIDUMP_TYPE(
    //        MiniDumpNormal | MiniDumpWithDataSegs
    //    );
    //    MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, type, &mdei, NULL, NULL);

    //    CloseHandle(hFile);
    //}


    return EXCEPTION_EXECUTE_HANDLER;
}

extern void patch();
extern bool init_resource();

void load_config() {
    CReg reg;
    if (!OpenGameReg(reg))
        return;
    int value = 0;
    if(reg.read_value("Windowed", value))
        g_cfg.windowed = value;
    if(reg.read_value("MovieSubtitle", value))
        g_cfg.sub_movie = value;
    if(reg.read_value("AudioSubtitle", value))
        g_cfg.sub_audio = value;
    if(reg.read_value("DXVK", value))
        g_cfg.dxvk = value;
    if (reg.read_value("DXVK_CODE", value))
        g_cfg.dxvk_code = value;
    if(reg.read_value("LockFPS", value))
        g_cfg.lock_fps = value;
    if(reg.read_value("VSync", value))
        g_cfg.vsync = value;
    if (reg.read_value("SMAALevel", value)) {
        g_cfg.smaa_level = value;
        fix_in_range(g_cfg.smaa_level, 0, 4);
    }
    if (reg.read_value("SMAAType", value)) {
        g_cfg.smaa_type = value;
        fix_in_range(g_cfg.smaa_type, 0, 2);
    }

    char tmp[12];
    auto ret = reg.read_data("Language", tmp, 12);
    tmp[11] = 0;
    if(ret && strlen(tmp) > 0)
        g_cfg.loc = tmp;
    else  // 读取系统语言
    {
        auto loc = system_local();
        std::transform(loc.begin(), loc.end(), loc.begin(), ::tolower);
        g_cfg.loc = std::move(loc);
    }
}

bool query_file(std::string& out, const char* name) {
    auto is_file = [](const std::string& path) { return fs::exists(path) && !fs::is_directory(path); };
    if (is_wide_screen()) {
        out = g_loc_dir + "wide_" + name;
        if (is_file(out))
            return true;
    }
    out = g_loc_dir + name;
    if (is_file(out))
        return true;
    if (is_wide_screen()) {
        out = g_res_dir + "wide_" + name;
        if (is_file(out))
            return true;
    }
    out = g_res_dir + name;
    return is_file(out);
}

void get_module_dir()
{
    if (!g_module_dir.empty())
        return;
    char buffer[1024]{ 0 };
    GetModuleFileNameA(NULL, buffer, 1024);
    g_module_dir = buffer;
    std::replace(g_module_dir.begin(), g_module_dir.end(), '\\', '/');
    auto pos = g_module_dir.rfind('/');
    g_module_dir = g_module_dir.substr(0, pos);
    if (g_module_dir.back() != '/')
        g_module_dir.push_back('/');

    g_res_dir = g_module_dir + "i18n/";
}

extern "C" BOOL WINAPI DllMain(
    HINSTANCE hinstDLL,
    DWORD fdwReason,
    LPVOID lpvReserved
) {
    switch (fdwReason) {
    case DLL_PROCESS_ATTACH:
    {
        g_hInstance = hinstDLL;
        load_config();
        get_module_dir();

        g_english = equalnc(g_cfg.loc.c_str(), "en-us");
        g_loc_dir = g_res_dir + g_cfg.loc + "/";
        g_metadata.load(g_res_dir+"/metadata.ini");
        // 非英语时加载资源, 资源加载失败则可选从英语启动
        if (!g_english && !init_resource())
        {
            if (!confirm_tr("Some resources cannot be loaded, do you want continue play this game in english?"))
                exit(1);
            g_cfg.loc = "en-us";
            g_english = true;
            g_loc_dir = g_res_dir + g_cfg.loc + "/";
        }
        SetUnhandledExceptionFilter(_UnhandledExceptionFilter_);
        patch();
    }
    break;
    case DLL_PROCESS_DETACH:
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    default:
        break;
    }
    return TRUE;
}
