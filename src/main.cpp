#include <time.h>
#include <minidumpapiset.h>
#pragma comment(lib, "dbghelp.lib")

extern "C" {
    __declspec(dllexport) void vietnam() {}
}

bool g_windowed = true;
int g_width = 800;
int g_height = 600;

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
