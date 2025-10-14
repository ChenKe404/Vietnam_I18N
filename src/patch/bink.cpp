#include <algorithm>
#include <hack/patch.h>
#include <hack/hook.h>
#include <game/video/Video.h>
#include "types.h"
#include "global.h"

std::mutex g_mtx_bink;
std::map<uint32_t, BinkState> g_bink_states;

void __stdcall on_bink_load(CVideo* vdo, const char* path) {
	if (!vdo || !path) return;
	std::string name(path);
	name = name.substr(0, name.rfind('.'));
	std::transform(name.begin(), name.end(), name.begin(), ::tolower);
	std::replace(name.begin(), name.end(), '\\', '/');
	auto pos = name.rfind('/');
	if (pos != name.npos)
		name = name.substr(pos + 1);

	std::lock_guard<std::mutex> lck(g_mtx_bink);
	auto it = g_subs_bink.find(name);
	if (it == g_subs_bink.end())
		return;

	auto dat = g_zip_loc.read(it->second.c_str());
	if (!dat) return;
	BinkState st;
	st.name = name;
	st.progress = 0;
	st.stop = false;
	st.sub.load(dat.get(), dat.size());
	g_bink_states[(uint32_t)vdo->pBink] = st;
}

void __stdcall on_bink_close(uint32_t hBink) {
	g_mtx_bink.lock();
	auto it = g_bink_states.find(hBink);
	if (it != g_bink_states.end())
		g_bink_states.erase(it);
	g_mtx_bink.unlock();
}

void __stdcall on_bink_frame(uint32_t hBink, float progress) {
	g_mtx_bink.lock();
	auto it = g_bink_states.find(hBink);
	if (it != g_bink_states.end())
		it->second.progress = progress;
	g_mtx_bink.unlock();
}

void __stdcall on_bink_stop(uint32_t hBink, bool yes) {
	g_mtx_bink.lock();
	auto it = g_bink_states.find(hBink);
	if (it != g_bink_states.end())
		it->second.stop = yes;
	g_mtx_bink.unlock();
}


struct Re_Video : public CVideo
{
	void Frame() {
		on_bink_frame((uint32_t)pBink, pBink->FrameNum / (double)pBink->Frames * 100);
		H_Frame(this);
	}
	DEF_HOOKMEM(0x0059FE20, &Re_Video::Frame, false, H_Frame);

	void Play() {
		on_bink_stop((uint32_t)pBink, false);
		return H_Play(this);
	}
	DEF_HOOKMEM(0x0059FAD0, &Re_Video::Play, false, H_Play);

	int Pause(BOOL a1) {
		if(pBink)
			on_bink_stop((uint32_t)pBink, true);
		return H_Pause(this, a1);
	}
	DEF_HOOKMEM(0x0059FB20, &Re_Video::Pause, false, H_Pause);

	int Stop() {
		if (pBink)
			on_bink_stop((uint32_t)pBink, true);
		return H_Stop(this);
	}
	DEF_HOOKMEM(0x0059FB00, &Re_Video::Stop, false, H_Stop);

	void Close() {
		if (pBink)
			on_bink_close((uint32_t)pBink);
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
		mov ecx, [esp + 0xC]	// CVideo*
		push ecx
		call on_bink_load
		mov ecx, 0x0059FD51
		jmp ecx
	}
}

void patch_bink()
{
	using namespace ck;

	Re_Video::H_Frame.hook();
	Re_Video::H_Play.hook();
	Re_Video::H_Pause.hook();
	Re_Video::H_Stop.hook();
	Re_Video::H_Close.hook();
	
	write_op(0x0059FD4C, patch_load, OP_JMP);
}