#include <hack/patch.h>
#include <hack/hook.h>
#include "types.h"
#include "game/global.h"
#include "game/render/TextRender.h"
#include "game/render/RenderDevice.h"
#include "subtitle.h"
#include "../smaa/SMAA.h"
#include "fps_limiter.hpp"

extern std::mutex g_mtx_audio;
extern std::mutex g_mtx_bink;
extern std::map<uint32_t, AudioState> g_audio_states;
extern std::map<uint32_t, BinkState> g_bink_states;
CFontDrawer g_font_dwr;
CSubtitleDrawer g_sub_dwr;
CFont g_font_sub;
SMAA* smaa = nullptr;
FPSLimiter limiter(60);

struct Re_CRenderDevice : public CRenderDevice
{
	BOOL CreateDevice(int a2) {
		auto ret = H_CreateDevice(this, a2);
		if (ret)
		{
			g_sub_dwr.attach(&g_font_dwr);
			const bool small_size = g_width <= 1024;

			auto dat = g_zip_loc.read(small_size ? "font_sub_s.ckf" : "font_sub_l.ckf");
			if (dat) g_font_sub.load(dat.get(), dat.size(), this->dev);
		}
		return ret;
	}
	DEF_HOOKMEM(0x004D0B45, &Re_CRenderDevice::CreateDevice, false, H_CreateDevice);
};

static inline HRESULT StretchSurface(IDirect3DDevice9* dev, IDirect3DSurface9* src, IDirect3DSurface9* dst) {
	if (!src || !dst)
		return S_FALSE;
	D3DSURFACE_DESC desc;
	src->GetDesc(&desc);
	RECT rc{ 0, 0,desc.Width, desc.Height };
	dst->GetDesc(&desc);
	rc.right = std::min((UINT)rc.right, desc.Width);
	rc.bottom = std::min((UINT)rc.bottom, desc.Height);
	return dev->StretchRect(src, &rc, dst, &rc, D3DTEXF_POINT);
}

IDirect3DTexture9* tex_color = nullptr;
IDirect3DTexture9* tex_depth = nullptr;
IDirect3DSurface9* sur_color = nullptr;
IDirect3DSurface9* sur_depth = nullptr;
static void smaa_draw(IDirect3DDevice9* dev) {
	if (g_cfg.smaa_level < 1)
		return;
	IDirect3DSurface9* final_sur_color = nullptr, *final_sur_depth = nullptr;
	dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &final_sur_color);
	dev->GetDepthStencilSurface(&final_sur_depth);
	if (!smaa && final_sur_color) {
		D3DSURFACE_DESC desc;

		// 深度/模版缓冲, 只有depth类型smaa需要
		if (g_cfg.smaa_type == 1)
		{
			final_sur_depth->GetDesc(&desc);
			if (!tex_depth && FAILED(dev->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &tex_depth, nullptr))) {
				g_cfg.smaa_level = 0;
				DXTRACE_MSG("Failed to create depth buffer texture!");
				return;
			}
			if (!sur_depth && FAILED(tex_depth->GetSurfaceLevel(0, &sur_depth))) {
				g_cfg.smaa_level = 0;
				DXTRACE_MSG("Failed to get surface from depth buffer texture!");
				return;
			}
		}

		final_sur_color->GetDesc(&desc);
		// 颜色缓冲, 每种smaa类型都需要
		if (!tex_color && FAILED(dev->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT, &tex_color, nullptr))) {
			g_cfg.smaa_level = 0;
			DXTRACE_MSG("Failed to create color buffer texture!");
			return;
		}
		if (!sur_color && FAILED(tex_color->GetSurfaceLevel(0, &sur_color))) {
			g_cfg.smaa_level = 0;
			DXTRACE_MSG("Failed to get surface from color buffer texture!");
			return;
		}

		smaa = new SMAA(dev, desc.Width, desc.Height, SMAA::PRESET_HIGH);
	}
	if (g_cfg.smaa_level < 1)
		return;
	// 将当前帧拷贝到颜色纹理
	if (StretchSurface(dev, final_sur_color, sur_color) != S_OK)
		return;
	if (g_cfg.smaa_type == 1) {
		// 将当前深度拷贝到深度纹理
		if (StretchSurface(dev, final_sur_depth, sur_depth) != S_OK)
			return;
		smaa->go(tex_depth, tex_color, final_sur_color, SMAA::INPUT_DEPTH);	// 深度检测模式
	} else {
		auto input = SMAA::INPUT_COLOR;	// 颜色检测模式
		if (g_cfg.smaa_type == 2) input = SMAA::INPUT_LUMA;	// 光照检测模式
		smaa->go(tex_color, tex_color, final_sur_color, input);
	}
}

static void custom_draw() {
	static std::vector<std::wstring*> g_str;

	const auto rh = g_width / 640.0f;
	const auto rv = g_height / 480.0f;
	using FL = CSubtitleDrawer::Flag;

	if (!g_font_sub.valid())
		return;

	// audio
	if (g_cfg.sub_audio)
	{
		std::lock_guard<std::mutex> lock(g_mtx_audio);
		g_font_dwr.setFont(&g_font_sub);

		static std::vector<AudioState*> primary;
		static std::vector<AudioState*> gradually;
		primary.clear();
		gradually.clear();
		for (auto& it : g_audio_states)
		{
			auto& st = it.second;
			if (st.stop || st.volume < 0.05)
				continue;
			if (st.gradually)
				gradually.push_back(&st);
			else
				primary.push_back(&st);
		}

		RECT rc{ 150 * rh, 0, 0 };
		rc.right = g_width - rc.left;
		rc.bottom = g_height - 10 * rv;
		g_sub_dwr.setRect(rc);
		g_sub_dwr.setAlign(ck::FontDrawer::AL_HCENTER | ck::FontDrawer::AL_BOTTOM);

		// 渐变声音字幕
		g_sub_dwr.begin();
		{
			static std::map<std::wstring, DWORD> map;
			const DWORD now = GetTickCount();
			for (auto& st : gradually)
			{
				if (!st->sub.fetch(st->progress, g_str))
					continue;
				for (auto& it : g_str)
					map[*it] = now;	// 刷新时间
			}
			constexpr auto timeout = 2500;
			// 按开始时间排序的
			std::vector<std::pair<DWORD, const std::wstring*>> sorted;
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
			for (auto& it : sorted)
			{
				auto opacoity = 1 - float(now - it.first) / timeout;	// 在超时的时间内添加半透明过渡效果
				g_sub_dwr.add(it.second, opacoity);
			}
		}

		// 主要声音字幕
		if (!primary.empty())
		{
			for (auto& st : primary)
			{
				if (!st->sub.fetch(st->progress, g_str))
					continue;
				for (auto& it : g_str)
					g_sub_dwr.add(it, st->volume);
			}
		}
		g_sub_dwr.end(FL::FL_BKG);


		// 次要声音字幕
		/*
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
			std::vector<std::pair<DWORD, const std::wstring*>> sorted;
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
		*/
	}


	// bink
	if(g_cfg.sub_movie)
	{
		std::lock_guard<std::mutex> lock(g_mtx_bink);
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
}

HRESULT __stdcall Re_EndScene(IDirect3DDevice9* dev) {
	custom_draw();
	smaa_draw(dev);
	//if (g_cfg.lock_fps)
		limiter.delay();
	return dev->EndScene();
}

NAKED_FUNC_NOINLINE
void patch_EndScene() {
	__asm {
		call Re_EndScene
		mov ecx, 0x004CD1CD
		jmp ecx
	}
}

void patch_render()
{
	using namespace ck;
	write_op(0x004CD1C7, patch_EndScene, OP_JMP);

	Re_CRenderDevice::H_CreateDevice.hook();
}