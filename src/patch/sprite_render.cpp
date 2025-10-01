#include <game/SpriteRender.h>
#include <game/global.h>
#include <game/definitions.h>
#include <hook/hook.h>
#include "font.h"

inline double normalize(int x,int width)
{
	return(double)x / (1.0 / width + width) + 1.0 / (width + width);
}

struct Re_CSpriteRender : public CSpriteRender
{
	CFont* _fnt;
	bool _loaded;

	BOOL Read(
		LPCSTR lpName,
		int nFalg,
		float a4,
		void* a5,
		int a6
	)
	{
		_fnt = false;
		auto load = [this](const char* name) {
			auto path = g_loc_dir + name + ".ckf";
			_fnt = new CFont;
			return _fnt->load(path.c_str(), g_d3d9_dev);
		};

		const char* name = 0;
		if (equal(lpName, "font_m.img"))
			name = "font_m";
		else if (equal(lpName, "font_m_hi.img"))
			name = "font_m_hi";

		if (equal(lpName, "font_s.img"))
			name = "font_s";
		else if (equal(lpName, "font_s_hi.img"))
			name = "font_s_hi";

		if (equal(lpName, "font_l.img"))
			name = "font_l";
		else if (equal(lpName, "font_l_hi.img"))
			name = "font_l_hi";

		//auto ret = H_Read(this, lpName, nFalg, a4, a5, a6);
		//return ret;

		if(name)
			load(name);
		if (!_fnt || _fnt->chrs().empty())
			return H_Read(this, lpName, nFalg, a4, a5, a6);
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
			it.nXofs = 0;//c.xoffset;
			it.nYofs = (-hdr.lineHeight) + c.yoffset;
			it.field_16 = 0;
			//it.nOX = 0;
			//it.nOY = 0;

			//pRects[i].left = XtoU(it.nX);
			//pRects[i].top = YtoV(it.nY);
			//pRects[i].right = XtoU(it.nWidth + it.nX);
			//pRects[i].bottom = YtoV(it.nHeight + it.nY);

			pRects[i].left = normalize(it.nX, pageSize);
			pRects[i].top = normalize(it.nY, pageSize);
			pRects[i].right = normalize(it.nX + it.nWidth, pageSize);
			pRects[i].bottom = normalize(it.nY + it.nHeight, pageSize);
		}

		pPages = RequestAllocate<CTexturePage*>(count_page, 40);
		std::string name_tex;
		for (int i = 0;i < count_page;++i)
		{
			auto& it = pages[i];
			name_tex = name;
			name_tex.append("_#").append(std::to_string(i));
			pPages[i] = g_mgr_texture->AddTexture(it, name_tex.c_str(), nFalg);
		}
		return true;
	}
	DEF_HOOKMEM(0x004D6A36, &Re_CSpriteRender::Read, false, H_Read)
};


void sprite_text_render()
{
	//Re_CTexturePage::H_CreateTexture.rehook();
	Re_CSpriteRender::H_Read.rehook();
}