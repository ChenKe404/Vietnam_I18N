#include <time.h>
#include <algorithm>
#include <minidumpapiset.h>
#pragma comment(lib, "dbghelp.lib")

extern "C" {
    __declspec(dllexport) void vietnam() {}
}

std::string g_module_dir;
std::string g_res_dir;
std::string g_loc_dir;
bool g_windowed = true;
int g_width = 800;
int g_height = 600;
ck::zipo g_zip;
ck::zipo g_zip_loc;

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
    g_loc_dir = g_module_dir + "i18n/zh-cn/";
}

HINSTANCE hInstance;
extern "C" BOOL WINAPI DllMain(
    HINSTANCE hinstDLL,
    DWORD fdwReason,
    LPVOID lpvReserved
) {
    switch (fdwReason) {
    case DLL_PROCESS_ATTACH:
    {
        hInstance = hinstDLL;
        get_module_dir();

        auto path = g_loc_dir + "loc.zip";
        g_zip_loc = ck::zip_open(path.c_str());
        if (!g_zip_loc.is_open())
            return FALSE;

        auto dat = g_zip_loc.read("text.ckt");
        if (!dat) return FALSE;
        g_text.load(dat.get(), dat.size());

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
