#include "sprite_render.h"
#include <game/global.h>
#include <game/definitions.h>
#include "font.h"

CFont g_font_s;
CFont g_font_m;
CFont g_font_l;

Re_CSpriteRender* g_srdr_font_s = nullptr;
Re_CSpriteRender* g_srdr_font_m = nullptr;
Re_CSpriteRender* g_srdr_font_l = nullptr;

inline double normalize(int x,int width)
{
	return(double)x / (1.0 / width + width) + 1.0 / (width + width);
}

BOOL Re_CSpriteRender::Read(
	LPCSTR lpName,
	int nFalg,
	float a4,
	void* a5,
	int a6
)
{
	auto load = [this](const char* name) {
		auto path = std::string(name) + ".ckf";
		if (_fnt->chrs().empty())
		{
			auto dat = g_zip_loc.read(path.c_str());
			if (!dat) return false;
			return _fnt->load(dat.get(), dat.size(), g_d3d9_dev);
		}
		return true;
	};

	_fnt = nullptr;
	const char* name = nullptr;
	if (equal(lpName, "font_s.img"))
	{
		name = "font_s";
		_fnt = &g_font_s;
		g_srdr_font_s = this;
	}
	else if (equal(lpName, "font_s_hi.img"))
	{
		name = "font_s_hi";
		_fnt = &g_font_s;
		g_srdr_font_s = this;
	}

	else if (equal(lpName, "font_m.img"))
	{
		name = "font_m";
		_fnt = &g_font_m;
		g_srdr_font_m = this;
	}
	else if (equal(lpName, "font_m_hi.img"))
	{
		name = "font_m_hi";
		_fnt = &g_font_m;
		g_srdr_font_m = this;
	}

	else if (equal(lpName, "font_l.img"))
	{
		name = "font_l";
		_fnt = &g_font_l;
		g_srdr_font_l = this;
	}
	else if (equal(lpName, "font_l_hi.img"))
	{
		name = "font_l_hi";
		_fnt = &g_font_l;
		g_srdr_font_l = this;
	}

	if (!_fnt || !name)
		return H_Read(this, lpName, nFalg, a4, a5, a6);
	if (_fnt)
		load(name);

	const auto& hdr = _fnt->header();
	const auto& chrs = _fnt->chrs();
	const auto& pages = _fnt->pages();
	const auto count_sprite = (int)chrs.size();
	const auto count_page = (int)pages.size();
	const auto pageSize = _fnt->pageSize();

	pInfo = RequestAllocate<CSpriteInfo>(1, 40);
	pInfo->nCountPage = count_page;
	pInfo->nCountSprite = count_sprite;
	pSprites = RequestAllocate<CSprite>(count_sprite, 40);
	pRects = RequestAllocate<RectF>(count_sprite, 40);
	for (int i = 0;i < count_sprite;++i)
	{
		auto& c = chrs[i];
		auto& it = pSprites[i];
		it.iPage = c.page;
		it.nHash = i;
		it.field_2 = 0;
		it.field_4 = 0;
		it.field_8 = 0;
		it.nX = c.x;
		it.nY = c.y;
		it.nWidth = c.width;
		it.nHeight = c.height;
		it.nXofs = 0;
		it.nYofs = -(hdr.lineHeight - hdr.padding[1] - hdr.padding[3]) + c.yoffset;
		it.field_16 = 0;
		//it.nOX = 0;
		//it.nOY = 0;

		// 纹理坐标
		pRects[i].left = XtoU(it.nX);
		pRects[i].top = YtoV(it.nY);
		pRects[i].right = XtoU(it.nWidth + it.nX);
		pRects[i].bottom = YtoV(it.nHeight + it.nY);
	}

	pPages = RequestAllocate<CTexturePage*>(count_page, 40);
	std::string name_tex;
	for (int i = 0;i < count_page;++i)
	{
		name_tex = name;
		name_tex.append("_#").append(std::to_string(i));
		pPages[i] = g_mgr_texture->AddTexture(pages[i], name_tex.c_str(), nFalg);
	}
	return true;
}

void patch_sprite_render()
{
	//Re_CTexturePage::H_CreateTexture.rehook();
	Re_CSpriteRender::H_Read.hook();
}