#include "sprite_render.h"
#include <game/global.h>
#include <game/definitions.h>
#include <hack/patch.h>
#include "font.h"

CFont g_font_s;
CFont g_font_m;
CFont g_font_l;

Re_CSpriteRender* g_srdr_font_s = nullptr;
Re_CSpriteRender* g_srdr_font_m = nullptr;
Re_CSpriteRender* g_srdr_font_l = nullptr;

Re_CSpriteRender* Re_CSpriteRender::constructor(void* a2, void* a3, void* a4) {
	H_constructor(this, a2, a3, a4);
	_fnt = nullptr;
	_loaded = false;
	_origin_size = 0;
	return this;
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

	LPCSTR oldName = nullptr;
	// 当大分辨率时, 游戏原始代码该使用font_l_hi的地方使用的却是font_m_hi, 
	// 这里做个判断, 让它使用font_l_hi, 方便我后续逻辑
	if (g_srdr_font_m && equal(lpName, "font_m_hi.img")) {
		oldName = lpName;
		lpName = "font_l_hi.img";
	}

	const bool small_size = g_width < 1024 || g_height < 768;
	const bool large_size = g_width >= 1920 && g_height >= 960;

	_fnt = nullptr;
	const char* name = nullptr;
	if (equal(lpName, "font_s.img") || equal(lpName, "font_s_hi.img"))
	{
		name = small_size ? "font_s_lo" : "font_s";
		name = large_size ? "font_m" : name;
		_fnt = &g_font_s;
		g_srdr_font_s = this;
	}
	else if (equal(lpName, "font_m.img") || equal(lpName, "font_m_hi.img"))
	{
		name = small_size ? "font_s" : "font_m";
		name = large_size ? "font_l" : name;
		_fnt = &g_font_m;
		g_srdr_font_m = this;
	}
	else if (equal(lpName, "font_l.img") || equal(lpName, "font_l_hi.img"))
	{
		name = small_size ? "font_m" : "font_l";
		name = large_size ? "font_l_hi" : name;
		_fnt = &g_font_l;
		g_srdr_font_l = this;
	}

	if (oldName)
		lpName = oldName;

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
	auto len = std::min(255, (int)strlen(lpName));
	strncpy(pInfo->lpName, lpName, len);
	pInfo->lpName[len] = '\0';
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
		//pRects[i].left = XtoU(it.nX);
		//pRects[i].top = YtoV(it.nY);
		//pRects[i].right = XtoU(it.nWidth + it.nX);
		//pRects[i].bottom = YtoV(it.nHeight + it.nY);

		pRects[i].left = (double)it.nX / pageSize;
		pRects[i].top = (double)it.nY / pageSize;
		pRects[i].right = (double)(it.nWidth + it.nX) / pageSize;
		pRects[i].bottom = (double)(it.nHeight + it.nY) / pageSize;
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

void Re_CSpriteRender::UpdateUV_Begin() {
	if (_origin_size == 0) {
		metadata_img d;
		if (!g_metadata.get(d, pInfo->lpName) || d.origin_w < 1 || d.origin_h < 1)
			_origin_size = 1;
		else
			_origin_size = (d.origin_w << 16) | d.origin_h;
	}
	else if(_origin_size > 1) {
		const double w = uint16_t(_origin_size >> 16), h = uint16_t(_origin_size);
		for (int i = 0; i < pInfo->nCountSprite;++i) {
			auto& spr = pSprites[i];
			if (spr.iPage >= pInfo->nCountPage)
				continue;
			const auto pg = pPages[spr.iPage];
			if (!pg) continue;
			// 还原为相对当前纹理大小
			spr.nWidth = round(spr.nWidth * (pg->nWidth / w));
			spr.nHeight = round(spr.nHeight * (pg->nHeight / h));
		}
	}
}

void Re_CSpriteRender::UpdateUV_End() {
	if (_origin_size > 1) {
		const double w = uint16_t(_origin_size >> 16), h = uint16_t(_origin_size);
		for (int i = 0; i < pInfo->nCountSprite;++i) {
			auto& spr = pSprites[i];
			if (spr.iPage >= pInfo->nCountPage)
				continue;
			const auto pg = pPages[spr.iPage];
			if (!pg) continue;
			// 设置为相对原始纹理大小
			spr.nWidth = round(spr.nWidth * (w / pg->nWidth));
			spr.nHeight = round(spr.nHeight * (h / pg->nHeight));
		}
	}
}

NAKED_FUNC_NOINLINE
void patch_UpdateUV_Begin() {
	__asm {
		mov ecx, esi
		push ebx
		call Re_CSpriteRender::UpdateUV_Begin
		xor ecx, ecx
		xor eax, eax
		// 循环开始
		mov edx, 0x004D73A8
		jmp edx
	}
}

NAKED_FUNC_NOINLINE
void patch_UpdateUV_End() {
	__asm {
		jb LOC_CONTINUE
		// 循环结束
		mov ecx, esi
		call Re_CSpriteRender::UpdateUV_End
		pop ebx
		mov ecx, 0x004D7422
		jmp ecx
		// 继续循环
	LOC_CONTINUE:
		mov edx, 0x004D73A8
		jmp edx
	}
}

static void* __cdecl patch_RequestAllocate01(int size, int a1) {
	using Fx = void* (*)(int, int);
	return Fx(0x0052BB5A)(sizeof(Re_CSpriteRender), a1);
}

void patch_sprite_render()
{
	using namespace ck;
	Re_CSpriteRender::H_constructor.hook();
	Re_CSpriteRender::H_Read.hook();

	write_op(0x004D73A3, patch_UpdateUV_Begin, OP_JMP);
	write_op(0x004D741B, patch_UpdateUV_End, OP_JMP);

	// 使游戏创建Re_CSpriteRender对象
	write_op(0x00428431, patch_RequestAllocate01, OP_CALL);
	write_op(0x00428B39, patch_RequestAllocate01, OP_CALL);
	write_op(0x0042961D, patch_RequestAllocate01, OP_CALL);
	write_op(0x004309A9, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430AA1, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430B9A, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430C95, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430CFC, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430D78, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430DB9, patch_RequestAllocate01, OP_CALL);
}