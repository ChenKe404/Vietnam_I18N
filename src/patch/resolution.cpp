#include <d3d9.h>
#include <hack/patch.h>
#include <hack/hook.h>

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

	D3DMULTISAMPLE_TYPE desiredMultiSample = D3DMULTISAMPLE_4_SAMPLES;
	DWORD multiSampleQuality = 0;

	// 检查适配器是否支持该多重采样类型
	if (SUCCEEDED(pDx9->CheckDeviceMultiSampleType(
		Adapter, DeviceType,
		pp->BackBufferFormat,
		pp->Windowed,
		desiredMultiSample, &multiSampleQuality)))
	{
		//pp->SwapEffect = D3DSWAPEFFECT_DISCARD;
		//pp->BackBufferFormat = D3DFMT_A8R8G8B8;
		//pp->AutoDepthStencilFormat = D3DFMT_D24S8;  // 24位深度+8位模板
		//pp->MultiSampleType = desiredMultiSample;
		//pp->MultiSampleQuality = multiSampleQuality > 0 ? multiSampleQuality - 1 : 0;
	}

	pp->Windowed = g_cfg.windowed;
	H_CreateDevice->unhook();
	return pDx9->CreateDevice(Adapter, DeviceType, hFocusWindow, BehaviorFlags, pp, pdi);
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

	H_patch_set_rect.hook();
}