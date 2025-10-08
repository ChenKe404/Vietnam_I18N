#include <game/global.h>
#include <game/render/TextRender.h>
#include <hack/patch.h>
#include "font.h"
#include "sprite_render.h"

extern Re_CSpriteRender* g_srdr_font_s;
extern Re_CSpriteRender* g_srdr_font_m;
extern Re_CSpriteRender* g_srdr_font_l;

struct Re_TextRender : public CTextRender
{
	CFont* _fnt;

	void* constructor(
		uint16_t** CharIdTable,
		int nBlockSize,
		int nBlcoks
	)
	{
		auto ret = H_constructor(this, CharIdTable, nBlockSize, nBlcoks);
		_fnt = nullptr;
		return ret;
	}
	DEF_HOOKMEM(0x004C9ACC, &Re_TextRender::constructor, false, H_constructor);

	int GetIDW(wchar_t c)
	{
		if(_fnt)
			return _fnt->id(c);
		return H_GetIDW(this, c);
	}
	DEF_HOOKMEM(0x004C9417, &Re_TextRender::GetIDW, false, H_GetIDW);

	bool Load(
		const char* lpFileName,
		const char* aSymbolChars
	)
	{
		// 禁用load, 否则游戏会使用原始字体字符水平偏移(xoffset)
		// 导致字符布局不正确
		//H_Load(this, lpFileName, aSymbolChars);
		return false;
	}
	DEF_HOOKMEM(0x004C9A1C, &Re_TextRender::Load, false, H_Load);

	int Bind(
		CSpriteRender* render,
		int CharStart,
		int CharEnd,
		int nCharWidth,
		int a6,
		BOOL bIsHiFont,
		int a8
	)
	{
		_fnt = nullptr;
		if (render == g_srdr_font_s)
			_fnt = g_srdr_font_s->_fnt;

		else if (render == g_srdr_font_m)
			_fnt = g_srdr_font_m->_fnt;

		else if (render == g_srdr_font_l)
			_fnt = g_srdr_font_l->_fnt;

		return H_Bind(this, render, CharStart, CharEnd, nCharWidth, a6, bIsHiFont, a8);
	}
	DEF_HOOKMEM(0x004C96CC, &Re_TextRender::Bind, false, H_Bind);
};

void* __cdecl patch_RequestAllocate01(int size, int a1)
{
	using Fx = void*(*)(int, int);
	return Fx(0x0052BB5A)(sizeof(Re_TextRender), a1);
}

void patch_text_render()
{
	using namespace ck;
	Re_TextRender::H_constructor.hook();
	Re_TextRender::H_GetIDW.hook();
	Re_TextRender::H_Load.hook();
	Re_TextRender::H_Bind.hook();

	write_op(0x00429658, patch_RequestAllocate01, OP_CALL);

	write_op(0x004309EB, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430AE3, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430BDC, patch_RequestAllocate01, OP_CALL);
}