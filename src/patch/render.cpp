#include <hack/patch.h>
#include <hack/hook.h>
#include "types.h"
#include "game/global.h"
#include "game/render/TextRender.h"
#include "game/render/RenderDevice.h"
#include "subtitle.h"

extern std::mutex g_mtx_audio;
extern std::mutex g_mtx_bink;
extern std::map<uint32_t, AudioState> g_audio_states;
extern std::map<uint32_t, BinkState> g_bink_states;
CFontDrawer g_font_dwr;
CSubtitleDrawer g_sub_dwr;
CFont g_font_12r;

static std::vector<std::wstring*> g_str;
struct Re_CRenderDevice : public CRenderDevice
{
	HRESULT EndScene()
	{
		const auto rh = g_width / 640.0f;
		const auto rv = g_height / 480.0f;
		using FL = CSubtitleDrawer::Flag;
		
		// audio
		g_mtx_audio.lock();
		{
			g_font_dwr.setFont(&g_font_12r);

			static std::vector<AudioState*> primary;
			static std::vector<AudioState*> secondary;
			primary.clear();
			secondary.clear();
			for (auto& it : g_audio_states)
			{
				auto& st = it.second;
				if (st.stop || st.volume < 0.05)
					continue;
				if (st.primary)
					primary.push_back(&st);
				else
					secondary.push_back(&st);
			}
			
			// 主要声音字幕
			if (!primary.empty())
			{
				RECT rc { 150 * rh, 0, 0 };
				rc.right = g_width - rc.left;
				rc.bottom = g_height - 10 * rv;

				g_sub_dwr.setRect(rc);
				g_sub_dwr.setAlign(ck::FontDrawer::AL_HCENTER | ck::FontDrawer::AL_BOTTOM);
				g_sub_dwr.begin();
				for (auto& st : primary)
				{
					if (!st->sub.fetch(st->progress, g_str))
						continue;
					for (auto& it : g_str)
						g_sub_dwr.add(it, st->volume);
				}
				g_sub_dwr.end(FL::FL_BKG);
			}
			

			// 次要声音字幕
			if (!secondary.empty())
			{
				static std::map<std::wstring, DWORD> map;
				g_font_dwr.setFont(&g_font_12r);
				RECT rc{ 10,10, 0, 0 };
				rc.right = (200 * rh) - 10;
				rc.bottom = (100 * rv) - 10;
				g_sub_dwr.setRect(rc);
				g_sub_dwr.setAlign(ck::FontDrawer::AL_LEFT | ck::FontDrawer::AL_TOP);
				const DWORD now = GetTickCount();
				for (auto& st : secondary)
				{
					if (!st->sub.fetch(st->progress, g_str))
						continue;
					for (auto& it : g_str)
						map[*it] = now;	// 刷新时间
				}
				constexpr auto timeout = 5000;
				// 按开始时间排序的
				std::vector<std::pair<DWORD,const std::wstring*>> sorted;
				auto iter = map.begin();
				while (iter != map.end())
				{
					if ((now - iter->second) > timeout)	// 超时删除
						iter = map.erase(iter);
					else
					{
						sorted.push_back({ iter->second,&iter->first });
						++iter;
					}
				}
				// 按时间顺序排序
				std::sort(sorted.begin(), sorted.end(), [](auto& a, auto& b) { return a.first < b.first; });
				g_sub_dwr.begin();
				for (auto& it : sorted)
				{
					auto opacoity = 1 - float(now - it.first) / timeout;	// 在超时的时间内添加半透明过渡效果
					g_sub_dwr.add(it.second, opacoity);
				}
				g_sub_dwr.end(FL::FL_BKG | FL::FL_BKG_TOTAL);
			}
		}
		g_mtx_audio.unlock();
		

		// bink
		g_mtx_bink.lock();
		{
			g_font_dwr.setFont(&g_font_m);

			RECT rc = {
				20 * rh,
				0, 0, 0
			};
			rc.right = g_width - rc.left;
			rc.bottom = g_height - 10 * rv;
			g_sub_dwr.setRect(rc);
			g_sub_dwr.setAlign(ck::FontDrawer::AL_HCENTER | ck::FontDrawer::AL_BOTTOM);
			g_sub_dwr.begin();
			for (auto& it : g_bink_states)
			{
				auto& st = it.second;
				if (st.stop || !st.sub.fetch(st.progress, g_str))
					continue;
				for (auto& it : g_str)
					g_sub_dwr.add(it);
			}
			g_sub_dwr.end(FL::FL_BKG);
		}
		g_mtx_bink.unlock();
		
		return H_EndScene(this);
	}
	DEF_HOOKMEM(0x004CD1A8, &Re_CRenderDevice::EndScene, false, H_EndScene);

	BOOL CreateDevice(int a2)
	{
		auto ret = H_CreateDevice(this, a2);
		if (ret)
		{
			g_sub_dwr.attach(&g_font_dwr);

			auto dat = g_zip_loc.read("font12r.ckf");
			if (dat) g_font_12r.load(dat.get(), dat.size(), this->dev);
		}
		return ret;
	}
	DEF_HOOKMEM(0x004D0B45, &Re_CRenderDevice::CreateDevice, false, H_CreateDevice);
};


void patch_render()
{
	Re_CRenderDevice::H_EndScene.hook();
	Re_CRenderDevice::H_CreateDevice.hook();
}