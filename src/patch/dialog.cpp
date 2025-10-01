#include <vector>
#include <hack/patch.h>
#include <hack/hook.h>
#include <game/Reg.h>

static std::vector <std::pair<int, int>> g_resolutions;
static int g_sel_width = 0, g_sel_height = 0;

WPARAM __stdcall patch_proc_settings(HWND, UINT, WPARAM, HWND);
DEF_HOOK(0x0041B858, patch_proc_settings, false, H_patch_proc_settings)
WPARAM __stdcall patch_proc_settings(HWND hDlg, UINT msg, WPARAM wParam, HWND hCtrl)
{
	const auto id = GetDlgCtrlID(hCtrl);
	const auto ret = H_patch_proc_settings(hDlg, msg, wParam, hCtrl);
	if (ret == 0)
		return ret;

	switch (id)
	{
	case 1020:	// 分辨率下拉框
	{
		auto i = SendMessageA(hCtrl, CB_GETCURSEL, 0, 0);
		if (i >= 0 && i < g_resolutions.size())
		{
			g_sel_width = g_resolutions[i].first;
			g_sel_height = g_resolutions[i].second;
		}
	}
	break;
	case 1:	// OK
	{
		g_width = g_sel_width;
		g_height = g_sel_height;
		CReg reg;
		if (reg.open(HKEY_LOCAL_MACHINE, REG_SETTINGS))
		{
			reg.set_value("ResWidth", g_width);
			reg.set_value("ResHeight", g_height);
		}
	}
	break;
	}

	return ret;
}

struct StartWndClass
{
	LPARAM __thiscall patch_on_resolution(
		HWND a1,
		int a2,
		int a3,
		int a4,
		int a5,
		int a6
	)
	{
		g_sel_width = g_width;
		g_sel_height = g_height;
		g_resolutions.clear();
		return H_patch_on_resolution(this, a1, a2, a3, a4, a5, a6);
	}
	DEF_HOOKMEM(0x00419DBC, &StartWndClass::patch_on_resolution, false, H_patch_on_resolution)
};

void __stdcall add_pair(int width, int height) {
	g_resolutions.push_back(std::make_pair(width, height));
}

// 下拉框添加分辨率时
__declspec(noinline) __declspec(naked)
void patch_on_add_resolution()
{
	static int w, h;
	_asm {
		mov ecx, dword ptr[ebp - 0x14]
		mov h, ecx
		mov ecx, dword ptr[ebp - 0x20]
		mov w, ecx
	}

	add_pair(w, h);

	_asm {
		push 0x143
		push dword ptr[ebp - 0x0C]
		mov ecx, 0x00419EA2
		jmp ecx
	}
}

// 初始分辨率
__declspec(noinline) __declspec(naked)
void patch_on_sel_resolution()
{
	// 当前分辨率索引
	static int idx = 0;
	for (int i = 0;i < g_resolutions.size();++i)
	{
		auto& it = g_resolutions[i];
		if (it.first == g_sel_width && it.second == g_sel_height)
		{
			idx = i;
			break;
		}
	}

	// 分辨率下拉框句柄
	static HWND wnd = 0;
	_asm {
		mov eax, idx
		mov [ebx - 0x10], eax
		mov eax, dword ptr[ebp - 0x0C]
		mov wnd, eax
	}
	SendMessageA(wnd, CB_SETCURSEL, idx, 0);

	_asm {
		mov eax, [ebp + 0Ch]
		mov [ebx + 8], eax
		mov edx, 0x00419F33
		jmp edx
	}
}

void patch_dialog()
{
	using namespace ck;

	CReg reg;
	if (reg.open(HKEY_LOCAL_MACHINE, REG_SETTINGS))
	{
		reg.read_value("ResWidth", g_width);
		reg.read_value("ResHeight", g_height);
		if (g_width < 1 || g_height < 1)
		{
			g_width = 800;
			g_height = 600;
		}
	}

	write_op(0x00419E9A, patch_on_add_resolution, OP_JMP);
	write_op(0x00419F2D, patch_on_sel_resolution, OP_JMP);

	H_patch_proc_settings.hook();
	StartWndClass::H_patch_on_resolution.hook();
}