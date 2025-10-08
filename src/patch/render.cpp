#include <hack/patch.h>
#include <hack/hook.h>
#include "types.h"

extern std::mutex g_mtx_audio;
extern std::map<uint32_t,AudioFrame> g_audio_frames;

struct Re_CRenderDevice
{
	HRESULT Present()
	{
		g_mtx_audio.lock();
		std::vector<AudioFrame*> vecs;
		for (auto& it : g_audio_frames)
		{
			auto& frm = it.second;
			//if (frm.id != 82807648)
				//continue;
			vecs.push_back(&frm);
		}

		if (!vecs.empty())
		{
			

			static char tmp[256]{ 0 };
			OutputDebugStringA(">>>>>>\n");
			for (auto& it : vecs)
			{
				auto& frm = *it;// it.second;
				sprintf(tmp, "ID:%d %3.3f (%d/%d)=%3.3f %d \n", 
					frm.id, frm.fProgress,
					frm.nCur, frm.nEndCur, (float)frm.nCur / frm.nEndCur * 100.0f,
					frm.bLooping
				);

				OutputDebugStringA(tmp);
			}
			OutputDebugStringA("<<<<<<\n");
		}
		g_mtx_audio.unlock();

		return H_Present(this);
	}
	DEF_HOOKMEM(0x004CD1D5, &Re_CRenderDevice::Present,false,H_Present);
};


void patch_render()
{
	Re_CRenderDevice::H_Present.hook();
}