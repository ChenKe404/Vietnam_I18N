#include <d3d9.h>
#include <hack/patch.h>
#include <hack/hook.h>
#include <game/Reg.h>
#include "../smaa/SMAA.h"

ck::HookItPtr H_Direct3DCreate9;
ck::HookItPtr H_CreateDevice;

// 游戏固定按4/3比例布局ui, 在宽屏下会导致垂直方向布局出问题
// 游戏通过获取当前游戏屏幕宽度除以640计算缩放比例, 垂直方向也是用的这个比例;
// 这里为了保持垂直方向的ui布局, 所以在宽屏时返回游戏屏幕的高度
int patch_ScreenWidth()
{
	return g_height;
}
DEF_HOOK(0x0040EBD7, patch_ScreenWidth, false, H_ScreenWidth);

HRESULT
WINAPI
New_CreateDevice(LPDIRECT3D9 pDx9,
	UINT					Adapter,
	D3DDEVTYPE				DeviceType,
	HWND					hFocusWindow,
	DWORD					BehaviorFlags,
	D3DPRESENT_PARAMETERS* pp,
	IDirect3DDevice9** pdi
)
{
	if(is_wide_screen())
		H_ScreenWidth.hook();

	pp->Windowed = g_cfg.windowed;
	if (g_cfg.vsync)
		pp->PresentationInterval = D3DPRESENT_INTERVAL_ONE;

	H_CreateDevice->unhook();
	return pDx9->CreateDevice(Adapter, DeviceType, hFocusWindow, BehaviorFlags, pp, pdi);
}

IDirect3D9*
WINAPI
New_Direct3DCreate9(UINT SDKVersion)
{
	using func_t = IDirect3D9 * (WINAPI*)(UINT);
	H_Direct3DCreate9->unhook();

	IDirect3D9* pD3D = nullptr;
	if (g_cfg.dxvk)
	{
		CReg reg;
		OpenGameReg(reg);
		reg.set_value("DXVK_CODE", 1);	// 首先写入DXVK错误码到注册表, DXVK初始化错误会直接终止程序
		if (g_cfg.dxvk_code != 0) 
		{
			warning_tr("The dxvk maybe cannot be run in this system environment!\nNow, dxvk will be disabled.");
			g_cfg.dxvk = false;
			g_cfg.dxvk_code = 0;
			reg.set_value("DXVK", 0);
			reg.set_value("DXVK_CODE", 0);
		}
		else 
		{
			auto hDll = LoadLibraryA("d3d9_dxvk.dll");
			if (!hDll)
				warning_tr("The \"d3d9_dxvk.dll\" cannot be found, using \"d3d9.dll\" now.");
			else {
				auto func = (func_t)GetProcAddress(hDll, "Direct3DCreate9");
				pD3D = func ? func(SDKVersion) : nullptr;
				reg.set_value("DXVK_CODE", pD3D ? 0 : -1);
			}
		}
	}

	if(!pD3D)
		pD3D = Direct3DCreate9(SDKVersion);

	if (!pD3D) {
		warning_tr("Cannot create DX9 instance! this is an unknown error.");
		H_Direct3DCreate9->hook();
	}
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

	H_patch_set_rect.hook();
}