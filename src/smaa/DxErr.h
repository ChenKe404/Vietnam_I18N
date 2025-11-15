/*==========================================================================;
 *
 *
 *  File:   dxerr.h
 *  Content:    DirectX Error Library Include File
 *
 ****************************************************************************/

#ifndef _DXERR_H_
#define _DXERR_H_

#ifdef __cplusplus
extern "C" {
#endif //__cplusplus

//
//  DXGetErrorString
//  
//  Desc:  Converts a DirectX HRESULT to a string 
//
//  Args:  HRESULT hr   Can be any error code from
//                      XACT XAUDIO2 XAPO XINPUT DXGI D3D10 D3DX10 D3D9 D3DX9 DDRAW DSOUND DINPUT DSHOW
//
//  Return: Converted string 
//
inline const TCHAR* WINAPI DXGetErrorString(__in HRESULT hr) {
#ifdef UNICODE
    return L"";
#else
    return "";
#endif
}

//
//  DXGetErrorDescription
//  
//  Desc:  Returns a string description of a DirectX HRESULT
//
//  Args:  HRESULT hr   Can be any error code from
//                      XACT XAUDIO2 XAPO XINPUT DXGI D3D10 D3DX10 D3D9 D3DX9 DDRAW DSOUND DINPUT DSHOW
//
//  Return: String description
//
inline const TCHAR* WINAPI DXGetErrorDescription(__in HRESULT hr) {
    static TCHAR buffer[512];
    DWORD result = FormatMessage(
        FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL,
        hr,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        buffer,
        512,
        NULL
    );
    return buffer;
}

//
//  DXTrace
//
//  Desc:  Outputs a formatted error message to the debug stream
//
//  Args:  CHAR* strFile   The current file, typically passed in using the 
//                         __FILE__ macro.
//         DWORD dwLine    The current line number, typically passed in using the 
//                         __LINE__ macro.
//         HRESULT hr      An HRESULT that will be traced to the debug stream.
//         CHAR* strMsg    A string that will be traced to the debug stream (may be NULL)
//         BOOL bPopMsgBox If TRUE, then a message box will popup also containing the passed info.
//
//  Return: The hr that was passed in.  
//
inline HRESULT WINAPI DXTrace(__in_z const char* strFile, __in DWORD dwLine, __in HRESULT hr, __in_z_opt const TCHAR* msg, __in BOOL bPopMsgBox) {
    const TCHAR* desc = DXGetErrorDescription(hr);
#define OutA OutputDebugStringA
#define Out OutputDebugString

    OutA("File : ");
    OutA(strFile); OutA("\n");

    OutA("Line : ");
    char tmp[64]{ 0 };
    itoa(dwLine, tmp, 10);
    OutA(tmp); OutA("\n");

    OutA("Code : 0x");
    itoa(hr, tmp, 16);
    OutA(tmp); OutA("\n");

    OutA("Desc : ");
    if (desc && strlen(desc) > 0)
        Out(desc);
    else
        OutA("Unknown error");
    OutA("\n");

    OutA("Message : "); Out(msg); OutA("\n");
    return S_OK;
#undef OutA
#undef Out
}

//
// Helper macros
//
#if defined(DEBUG) | defined(_DEBUG)
#define DXTRACE_MSG(str)              DXTrace( __FILE__, (DWORD)__LINE__, 0, str, FALSE )
#define DXTRACE_ERR(str,hr)           DXTrace( __FILE__, (DWORD)__LINE__, hr, str, FALSE )
#define DXTRACE_ERR_MSGBOX(str,hr)    DXTrace( __FILE__, (DWORD)__LINE__, hr, str, TRUE )
#else
#define DXTRACE_MSG(str)              (0L)
#define DXTRACE_ERR(str,hr)           (hr)
#define DXTRACE_ERR_MSGBOX(str,hr)    (hr)
#endif


#ifdef __cplusplus
}
#endif //__cplusplus

#endif // _DXERR_H_
