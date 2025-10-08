#include <algorithm>
#include <hack/patch.h>
#include <hack/hook.h>
#include <game/video/Video.h>

void __stdcall on_bink_load(int hBink, const char* path)
{
	if (!path) return;
	std::string str(path);
	std::transform(str.begin(), str.end(), str.begin(), ::toupper);
	std::replace(str.begin(), str.end(), '\\', '/');
	auto pos = str.rfind('/');
	if (pos != str.npos)
		str = str.substr(pos + 1);
	
	OutputDebugStringA(str.c_str());
	OutputDebugStringA("\n");
}

void __stdcall on_bink_close(BINK* hBink)
{

}

void __stdcall on_bink_frame(BINK* hBink, float progress)
{
	OutputDebugStringA(std::to_string(progress).c_str());
	OutputDebugStringA("\n");
}

struct Re_Video : public CVideo
{
	void Frame()
	{
		on_bink_frame(pBink, pBink->FrameNum / (double)pBink->Frames * 100);
		H_Frame(this);
	}
	DEF_HOOKMEM(0x0059FE20, &Re_Video::Frame, false, H_Frame);

	void Close()
	{
		on_bink_close(pBink);
		H_Close(this);
	}
	DEF_HOOKMEM(0x0059FA80, &Re_Video::Close, false, H_Close);
};

NAKED_FUNC_NOINLINE
void patch_load()
{
	_asm {
		mov eax, 0x0059F990
		call eax
		mov ecx, [esp + 0x14]	// path
		push ecx
		mov ecx, [esp + 0x8]	// hBink
		push ecx
		call on_bink_load
		mov ecx, 0x0059FD51
		jmp ecx
	}
}

void patch_bink()
{
	using namespace ck;

	//Re_Video::H_Close.hook();
	//Re_Video::H_Frame.hook();
	//write_op(0x0059FD4C, patch_load, OP_JMP);
}