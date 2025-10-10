#include <hack/patch.h>
#include <hack/hook.h>
#include "types.h"
#include "game/global.h"
#include "game/render/TextRender.h"
#include "subtitle.h"

extern std::mutex g_mtx_audio;
extern std::map<uint32_t, AudioState> g_audio_states;
CFontDrawer g_font_dwr;
CSubtitleDrawer g_sub_dwr;

static std::vector<std::wstring*> g_str;
struct Re_CRenderDevice
{
	HRESULT EndScene()
	{
		g_mtx_audio.lock();
		g_sub_dwr.attach(&g_font_dwr);
		g_sub_dwr.setAlign(ck::FontDrawer::AL_HCENTER | ck::FontDrawer::AL_BOTTOM);
		g_sub_dwr.setBox({ 20,g_height - 40,g_width - 40, 36 });

		g_sub_dwr.begin();
		for (auto& it : g_audio_states)
		{
			auto& st = it.second;
			if (!st.sub.fetch(st.fProgress, g_str))
				continue;
			for (auto& it : g_str)
				g_sub_dwr.add(it);
		}
		g_sub_dwr.end();
		g_mtx_audio.unlock();

		//if (g_sub_dwr1.ready())
		//{
		//	g_sub_dwr1.beginDraw();
		//	auto text = L"Hello World";
		//	auto box = g_sub_dwr1.draw(text, true, 50, 0, 200, 200);
		//	box.adjust(-5, -3, 10, 6);
		//	g_sub_dwr1.drawBackground(box, ck::argb(0x66, 0, 0, 0));
		//	g_sub_dwr1.draw(text, false, 50, 0, 200, 200);
		//	g_sub_dwr1.endDraw();
		//}
		
		return H_EndScene(this);
	}
	DEF_HOOKMEM(0x004CD1A8, &Re_CRenderDevice::EndScene, false, H_EndScene);

	HRESULT Present()
	{
		/*
		g_mtx_audio.lock();
		std::vector<AudioState*> vecs;
		for (auto& it : g_audio_states)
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
		*/

		return H_Present(this);
	}
	DEF_HOOKMEM(0x004CD1D5, &Re_CRenderDevice::Present,false,H_Present);
};


void patch_render()
{
	Re_CRenderDevice::H_EndScene.hook();
	Re_CRenderDevice::H_Present.hook();
}