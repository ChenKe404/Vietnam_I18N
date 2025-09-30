#include <d3d9.h>
#include "common/patch.h"
#include "hook/hook.h"

ck::HookItPtr H_Direct3DCreate9;
ck::HookItPtr H_CreateDevice;

HRESULT
WINAPI
New_CreateDevice(LPDIRECT3D9 pDx9,
	UINT					Adapter,
	D3DDEVTYPE				DeviceType,
	HWND					hFocusWindow,
	DWORD					BehaviorFlags,
	D3DPRESENT_PARAMETERS* pPresentsentationParameters,
	IDirect3DDevice9** pPresentturnedDeviceInterface
)
{
	pPresentsentationParameters->Windowed = g_windowed;
	H_CreateDevice->unhook();
	return pDx9->CreateDevice(Adapter, DeviceType, hFocusWindow, BehaviorFlags, pPresentsentationParameters, pPresentturnedDeviceInterface);
}

IDirect3D9*
WINAPI
New_Direct3DCreate9(UINT SDKVersion)
{
	H_Direct3DCreate9->unhook();
	IDirect3D9* pD3D = Direct3DCreate9(SDKVersion);
	if (!pD3D) H_Direct3DCreate9->hook();
	else
	{
		H_CreateDevice = ck::make_hook(pD3D, 17, New_CreateDevice);
		H_CreateDevice->hook();
	}
	return pD3D;
}

__declspec(noinline) __declspec(naked)
void patch_set_rect()
{
	static int adr = 0x0042F7D5;
	__asm {
		mov ecx, g_height
		mov dword ptr [eax+4], ecx
		mov ecx, g_width
		mov dword ptr [eax], ecx
		push dword ptr[eax + 4]	// bottom
		push dword ptr[eax]		// right
		jmp adr
	}
}
DEF_HOOK(0x0042F7D0, patch_set_rect, false, H_patch_set_rect)


void patch_resolution()
{
	H_Direct3DCreate9 = ck::make_hook("d3d9.dll", "Direct3DCreate9", New_Direct3DCreate9);
	H_Direct3DCreate9->hook();

	H_patch_set_rect.rehook();
}